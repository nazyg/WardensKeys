#include "WKPolishSubsystem.h"
#include "WKSearchSpot.h"

#include "Components/InputComponent.h"
#include "Components/LightComponent.h"
#include "Engine/PointLight.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"

#include "AIController.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/GameModeBase.h"
#include "Perception/PawnSensingComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Navigation/PathFollowingComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"

namespace WKPolish
{
	static bool ReadBool(const UObject* Obj, FName Name, bool& bFound)
	{
		bFound = false;
		if (!Obj) return false;
		if (const FBoolProperty* Prop = FindFProperty<FBoolProperty>(Obj->GetClass(), Name))
		{
			bFound = true;
			return Prop->GetPropertyValue_InContainer(Obj);
		}
		return false;
	}

	static bool ReadNumber(const UObject* Obj, FName Name, double& Out)
	{
		if (!Obj) return false;
		if (const FNumericProperty* Prop = CastField<FNumericProperty>(Obj->GetClass()->FindPropertyByName(Name)))
		{
			const void* Value = Prop->ContainerPtrToValuePtr<void>(Obj);
			Out = Prop->IsInteger() ? static_cast<double>(Prop->GetSignedIntPropertyValue(Value)) : Prop->GetFloatingPointPropertyValue(Value);
			return true;
		}
		return false;
	}

	static void WriteNumber(UObject* Obj, FName Name, double NewValue)
	{
		if (!Obj) return;
		if (FNumericProperty* Prop = CastField<FNumericProperty>(Obj->GetClass()->FindPropertyByName(Name)))
		{
			void* Value = Prop->ContainerPtrToValuePtr<void>(Obj);
			if (Prop->IsInteger()) Prop->SetIntPropertyValue(Value, static_cast<int64>(NewValue));
			else Prop->SetFloatingPointPropertyValue(Value, NewValue);
		}
	}

	static bool IsBlueprintNamed(const AActor* Actor, const TCHAR* Prefix)
	{
		return Actor && Actor->GetClass()->GetName().StartsWith(Prefix);
	}

	// Tuning
	constexpr float FootstepStride = 210.f;      // cm per step; interval = stride / speed
	constexpr float FootstepMinInterval = 0.28f;
	constexpr float FootstepMaxInterval = 0.6f;
	constexpr float FootstepVolume = 0.8f;
	constexpr float FootstepCrouchVolume = 0.25f;
	constexpr float PatrolWaitAtPoint = 1.0f;    // seconds a Warden waits at each patrol point
	constexpr float PatrolAcceptRadius = 60.f;

	// Balance (overrides the Blueprint defaults at runtime)
	constexpr double ChaseSpeedBase = 570.0;     // BP default 550; player walk speed is 500
	constexpr double ChaseSpeedPerKey = 30.0;    // replaces the Blueprint's per-key increase
	constexpr double ChaseSpeedMax = 700.0;      // below sprint (800) so escaping is always possible
	constexpr double StaminaDrain = 20.0;        // BP default 25 -> sprint lasts 5 s instead of 4
	constexpr float CatchRadius = 75.f;          // BP default 100
	constexpr float VisionHalfAngle = 45.f;      // BP default 60
	constexpr float NoiseRadiusWalk = 450.f;     // Wardens hear footsteps within this distance
	constexpr float NoiseRadiusSprint = 1000.f;  // crouching makes no noise
	constexpr float SprintSpeedThreshold = 650.f;
	constexpr float NoiseCooldown = 1.5f;

	// Giving up a chase
	constexpr float ChaseLoseDistance = 1400.f;  // further than this: Warden gives up at once
	constexpr float ChaseLoseSightTime = 2.0f;   // out of sight this long: Warden gives up
	constexpr float ChaseSightRange = 1200.f;    // also applied as the Warden's PawnSensing sight radius
	constexpr float ReaggroCooldown = 4.0f;      // after giving up, the Warden ignores the player this long

	// Searchable furniture
	constexpr int32 DecoySpots = 6;            // empty lockers/nightstands/crates
	constexpr float SearchNoiseRadius = 500.f;  // Wardens this close hear the player searching

	// Music
	constexpr float CalmMusicVolume = 0.35f;
	constexpr float CalmMusicDuckedVolume = 0.08f;
	constexpr float ChaseMusicVolume = 0.55f;
	constexpr float ChaseFadeIn = 0.6f;
	constexpr float ChaseFadeOut = 2.5f;
	constexpr float ChaseEndDelay = 2.0f;        // keep chase music a moment after the Warden gives up
}

// ---------------------------------------------------------------------------
// Subsystem

bool UWKPolishSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UWKPolishSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	InWorld.SpawnActor<AWKPolishManager>(AWKPolishManager::StaticClass(), FTransform::Identity, Params);
}

// ---------------------------------------------------------------------------
// Burst VFX

AWKBurst::AWKBurst()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(RootComponent);
	Flash->SetIntensityUnits(ELightUnits::Candelas);
	Flash->SetIntensity(0.f);
	Flash->SetAttenuationRadius(500.f);
	Flash->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	BitMesh = SphereMesh.Object;
}

void AWKBurst::Spawn(UWorld* World, const FVector& Location, UMaterialInterface* Material,
	const FLinearColor& LightColor, int32 Count, float Speed, float InLifetime)
{
	if (!World) return;
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AWKBurst* Burst = World->SpawnActor<AWKBurst>(AWKBurst::StaticClass(), FTransform(Location), Params))
	{
		Burst->Start(Material, LightColor, Count, Speed, InLifetime);
	}
}

void AWKBurst::Start(UMaterialInterface* Material, const FLinearColor& LightColor, int32 Count, float Speed, float InLifetime)
{
	Lifetime = FMath::Max(0.1f, InLifetime);
	FlashIntensity = 60.f;
	Flash->SetLightColor(LightColor);
	Flash->SetIntensity(FlashIntensity);

	const FVector Origin = GetActorLocation();
	for (int32 i = 0; i < Count; ++i)
	{
		UStaticMeshComponent* Bit = NewObject<UStaticMeshComponent>(this);
		Bit->SetStaticMesh(BitMesh);
		if (Material) Bit->SetMaterial(0, Material);
		Bit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bit->SetCastShadow(false);
		Bit->SetupAttachment(RootComponent);
		Bit->RegisterComponent();
		Bit->SetWorldLocation(Origin);
		Bit->SetWorldScale3D(FVector(BitScale));
		Bits.Add(Bit);

		// Random direction in the upper hemisphere, mostly outward and up.
		FVector Dir = FMath::VRand();
		Dir.Z = FMath::Abs(Dir.Z) * 0.8f + 0.4f;
		Velocities.Add(Dir.GetSafeNormal() * Speed * FMath::FRandRange(0.6f, 1.1f));
	}
}

void AWKBurst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	const float T = FMath::Clamp(Age / Lifetime, 0.f, 1.f);
	if (T >= 1.f)
	{
		Destroy();
		return;
	}

	for (int32 i = 0; i < Bits.Num(); ++i)
	{
		if (!Bits[i]) continue;
		Velocities[i].Z -= 980.f * 0.6f * DeltaSeconds;
		Velocities[i] *= 1.f - 1.5f * DeltaSeconds; // drag
		Bits[i]->SetWorldLocation(Bits[i]->GetComponentLocation() + Velocities[i] * DeltaSeconds);
		Bits[i]->SetWorldScale3D(FVector(BitScale * (1.f - T)));
	}
	Flash->SetIntensity(FlashIntensity * FMath::Square(1.f - T));
}

// ---------------------------------------------------------------------------
// Manager

AWKPolishManager::AWKPolishManager()
{
	PrimaryActorTick.bCanEverTick = true;
	SetActorHiddenInGame(true);
	SetCanBeDamaged(false);
}

void AWKPolishManager::BeginPlay()
{
	Super::BeginPlay();

	for (int32 i = 1; i <= 4; ++i)
	{
		const FString Path = FString::Printf(TEXT("/Game/GAME3020/Audio/SFX_Footstep_0%d.SFX_Footstep_0%d"), i, i);
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path))
		{
			FootstepSounds.Add(Sound);
		}
	}
	KeyMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/GAME3020/Materials/M_Key.M_Key"));
	TrapMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/GAME3020/Materials/M_AlarmTriggered.M_AlarmTriggered"));

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (WKPolish::IsBlueprintNamed(Actor, TEXT("BP_Key")))
		{
			Actor->OnDestroyed.AddUniqueDynamic(this, &AWKPolishManager::HandleKeyDestroyed);
		}
		else if (WKPolish::IsBlueprintNamed(Actor, TEXT("BP_AlarmTrap")))
		{
			bool bFound = false;
			const bool bArmed = WKPolish::ReadBool(Actor, TEXT("IsArmed"), bFound);
			if (bFound)
			{
				Traps.Add(Actor);
				TrapArmed.Add(bArmed);
			}
		}
	}

	SetupWardens();
	ApplyTuning();
	SetupSearchSpots();
	BindInteractKey();

	if (USoundBase* Calm = LoadObject<USoundBase>(nullptr, TEXT("/Game/GAME3020/Audio/MUS_Calm_Loop.MUS_Calm_Loop")))
	{
		CalmMusic = UGameplayStatics::CreateSound2D(this, Calm, 1.f, 1.f, 0.f, nullptr, false, false);
		if (CalmMusic) CalmMusic->FadeIn(2.0f, WKPolish::CalmMusicVolume);
	}
	if (USoundBase* Chase = LoadObject<USoundBase>(nullptr, TEXT("/Game/GAME3020/Audio/MUS_Chase_Loop.MUS_Chase_Loop")))
	{
		ChaseMusic = UGameplayStatics::CreateSound2D(this, Chase, 1.f, 1.f, 0.f, nullptr, false, false);
	}
}

void AWKPolishManager::SetupSearchSpots()
{
	UWorld* World = GetWorld();
	if (!World) return;

	TArray<AActor*> Keys;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (WKPolish::IsBlueprintNamed(*It, TEXT("BP_Key"))) Keys.Add(*It);
	}
	if (Keys.Num() == 0) return;

	FRandomStream Rng(3020);
	auto FloorAt = [World](const FVector& P, const AActor* Ignore) -> FVector
	{
		FHitResult Hit;
		FCollisionQueryParams Params(TEXT("WKSearchFloor"), false, Ignore);
		if (World->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 50), P - FVector(0, 0, 500), ECC_Visibility, Params))
		{
			return Hit.ImpactPoint;
		}
		return P - FVector(0, 0, 50);
	};
	auto SpawnSpot = [this, World, &Rng](const FVector& Floor, AActor* Key)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FRotator Yaw(0.f, 90.f * Rng.RandRange(0, 3), 0.f);
		if (AWKSearchSpot* Spot = World->SpawnActor<AWKSearchSpot>(AWKSearchSpot::StaticClass(), FTransform(Yaw, Floor), Params))
		{
			Spot->Init(static_cast<EWKSearchStyle>(Rng.RandRange(0, 2)), Key);
			SearchSpots.Add(Spot);
		}
	};

	// One piece of furniture where each key was; the key hides inside it.
	TArray<FVector> Used;
	for (AActor* Key : Keys)
	{
		const FVector Floor = FloorAt(Key->GetActorLocation(), Key);
		SpawnSpot(Floor, Key);
		Used.Add(Floor);
	}

	// The glowing lights over the keys would give them away: switch those off.
	for (TActorIterator<APointLight> It(World); It; ++It)
	{
		for (AActor* Key : Keys)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Key->GetActorLocation()) < 250.f)
			{
				It->GetLightComponent()->SetVisibility(false);
				break;
			}
		}
	}

	// Empty decoys near the keys, so the player has to search.
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);
	const ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	int32 Placed = 0;
	for (int32 Attempt = 0; Nav && Placed < WKPolish::DecoySpots && Attempt < 60; ++Attempt)
	{
		const FVector Origin = Keys[Rng.RandRange(0, Keys.Num() - 1)]->GetActorLocation();
		FNavLocation NavLoc;
		if (!Nav->GetRandomReachablePointInRadius(Origin, 1200.f, NavLoc)) continue;
		bool bTooClose = Player && FVector::Dist2D(NavLoc.Location, Player->GetActorLocation()) < 600.f;
		for (const FVector& U : Used) bTooClose |= FVector::Dist2D(U, NavLoc.Location) < 400.f;
		if (bTooClose) continue;
		const FVector Floor = FloorAt(NavLoc.Location, nullptr);
		SpawnSpot(Floor, nullptr);
		Used.Add(Floor);
		++Placed;
	}
}

void AWKPolishManager::BindInteractKey()
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (bInteractBound || !PC) return;
	EnableInput(PC);
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AWKPolishManager::HandleInteract);
		InputComponent->BindKey(EKeys::Gamepad_FaceButton_Left, IE_Pressed, this, &AWKPolishManager::HandleInteract);
		bInteractBound = true;
	}
}

void AWKPolishManager::HandleInteract()
{
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!Player) return;
	AWKSearchSpot* Best = nullptr;
	float BestDist = AWKSearchSpot::InteractRange;
	for (const TWeakObjectPtr<AWKSearchSpot>& SpotPtr : SearchSpots)
	{
		AWKSearchSpot* Spot = SpotPtr.Get();
		if (!Spot || !Spot->CanSearch()) continue;
		const float D = FVector::Dist2D(Spot->GetActorLocation(), Player->GetActorLocation());
		if (D <= BestDist) { BestDist = D; Best = Spot; }
	}
	if (Best)
	{
		Best->StartSearch();
		AlertWardensToNoise(Best->GetActorLocation(), WKPolish::SearchNoiseRadius);
	}
}

void AWKPolishManager::TickMusic(float DeltaSeconds)
{
	bool bAnyChasing = false;
	for (const FWardenPatrol& Patrol : Patrols)
	{
		bool bFound = false;
		bAnyChasing |= WKPolish::ReadBool(Patrol.Warden.Get(), TEXT("IsChasing"), bFound);
	}
	NoChaseTime = bAnyChasing ? 0.f : NoChaseTime + DeltaSeconds;

	if (bAnyChasing && !bChaseMusicOn)
	{
		bChaseMusicOn = true;
		if (ChaseMusic) ChaseMusic->FadeIn(WKPolish::ChaseFadeIn, WKPolish::ChaseMusicVolume);
		if (CalmMusic) CalmMusic->AdjustVolume(WKPolish::ChaseFadeIn, WKPolish::CalmMusicDuckedVolume);
	}
	else if (!bAnyChasing && bChaseMusicOn && NoChaseTime >= WKPolish::ChaseEndDelay)
	{
		bChaseMusicOn = false;
		if (ChaseMusic) ChaseMusic->FadeOut(WKPolish::ChaseFadeOut, 0.f);
		if (CalmMusic) CalmMusic->AdjustVolume(WKPolish::ChaseFadeOut, WKPolish::CalmMusicVolume);
	}
}

void AWKPolishManager::ApplyTuning()
{
	if (ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0))
	{
		WKPolish::WriteNumber(Player, TEXT("StaminaDrain"), WKPolish::StaminaDrain);
	}
	for (const FWardenPatrol& Patrol : Patrols)
	{
		APawn* Warden = Patrol.Warden.Get();
		if (!Warden) continue;
		if (UPawnSensingComponent* Sensing = Warden->FindComponentByClass<UPawnSensingComponent>())
		{
			Sensing->SetPeripheralVisionAngle(WKPolish::VisionHalfAngle);
			Sensing->SightRadius = WKPolish::ChaseSightRange;
		}
		TArray<USphereComponent*> Spheres;
		Warden->GetComponents(Spheres);
		for (USphereComponent* Sphere : Spheres)
		{
			if (Sphere->GetName().Contains(TEXT("CatchRange")))
			{
				Sphere->SetSphereRadius(WKPolish::CatchRadius, true);
			}
		}
	}
	TickDifficultyCap();
}

void AWKPolishManager::TickDifficultyCap()
{
	double Keys = 0.0;
	WKPolish::ReadNumber(UGameplayStatics::GetGameMode(this), TEXT("KeysCollected"), Keys);
	const double Chase = FMath::Min(WKPolish::ChaseSpeedBase + WKPolish::ChaseSpeedPerKey * Keys, WKPolish::ChaseSpeedMax);

	for (const FWardenPatrol& Patrol : Patrols)
	{
		ACharacter* Warden = Cast<ACharacter>(Patrol.Warden.Get());
		if (!Warden) continue;
		WKPolish::WriteNumber(Warden, TEXT("ChaseSpeed"), Chase);
		bool bFound = false;
		if (WKPolish::ReadBool(Warden, TEXT("IsChasing"), bFound) && Warden->GetCharacterMovement())
		{
			Warden->GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(Chase);
		}
	}
}

void AWKPolishManager::AlertWardensToNoise(const FVector& Location, float Radius)
{
	if (Radius <= 0.f) return;
	for (FWardenPatrol& Patrol : Patrols)
	{
		APawn* Warden = Patrol.Warden.Get();
		if (!Warden || Patrol.NoiseCooldown > 0.f) continue;
		bool bFound = false;
		if (WKPolish::ReadBool(Warden, TEXT("IsChasing"), bFound)) continue;
		if (FVector::Dist(Warden->GetActorLocation(), Location) > Radius) continue;

		if (CallInvestigate(Warden, Location))
		{
			Patrol.NoiseCooldown = WKPolish::NoiseCooldown;
		}
	}
}

bool AWKPolishManager::CallInvestigate(APawn* Warden, const FVector& Location)
{
	UFunction* Func = Warden ? Warden->FindFunction(TEXT("InvestigateNoise")) : nullptr;
	if (!Func) return false;
	FStructProperty* LocProp = FindFProperty<FStructProperty>(Func, TEXT("NoiseLocation"));
	if (!LocProp || LocProp->Struct != TBaseStructure<FVector>::Get()) return false;

	uint8* Params = static_cast<uint8*>(FMemory_Alloca(Func->ParmsSize));
	FMemory::Memzero(Params, Func->ParmsSize);
	for (TFieldIterator<FProperty> It(Func); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		It->InitializeValue_InContainer(Params);
	}
	*LocProp->ContainerPtrToValuePtr<FVector>(Params) = Location;
	Warden->ProcessEvent(Func, Params);
	for (TFieldIterator<FProperty> It(Func); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		It->DestroyValue_InContainer(Params);
	}
	return true;
}

void AWKPolishManager::StopChase(FWardenPatrol& Patrol)
{
	ACharacter* Warden = Cast<ACharacter>(Patrol.Warden.Get());
	AAIController* AI = Warden ? Cast<AAIController>(Warden->GetController()) : nullptr;
	if (!AI) return;

	if (FBoolProperty* Prop = FindFProperty<FBoolProperty>(Warden->GetClass(), TEXT("IsChasing")))
	{
		Prop->SetPropertyValue_InContainer(Warden, false);
	}
	Patrol.bWasChasing = false;
	AI->StopMovement();
	double PatrolSpeed = 250.0;
	WKPolish::ReadNumber(Warden, TEXT("PatrolSpeed"), PatrolSpeed);
	if (Warden->GetCharacterMovement()) Warden->GetCharacterMovement()->MaxWalkSpeed = static_cast<float>(PatrolSpeed);
}

void AWKPolishManager::TickChaseGiveUp(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!World || !Player) return;
	const float Now = World->GetTimeSeconds();

	for (FWardenPatrol& Patrol : Patrols)
	{
		ACharacter* Warden = Cast<ACharacter>(Patrol.Warden.Get());
		AAIController* AI = Warden ? Cast<AAIController>(Warden->GetController()) : nullptr;
		if (!AI) continue;

		bool bFound = false;
		const bool bChasing = WKPolish::ReadBool(Warden, TEXT("IsChasing"), bFound);

		// Just gave up: the Warden ignores the player for a while, so it does not
		// spot them again straight away and restart the chase.
		if (Patrol.ReaggroCooldown > 0.f)
		{
			Patrol.ReaggroCooldown -= DeltaSeconds;
			if (bChasing) StopChase(Patrol);
			if (Patrol.ReaggroCooldown <= 0.f)
			{
				if (UPawnSensingComponent* Sensing = Warden->FindComponentByClass<UPawnSensingComponent>())
				{
					Sensing->SetSensingUpdatesEnabled(true);
				}
			}
			continue;
		}

		if (!bChasing)
		{
			Patrol.bWasChasing = false;
			continue;
		}

		const float Dist = FVector::Dist(Warden->GetActorLocation(), Player->GetActorLocation());
		const bool bCanSee = Dist <= WKPolish::ChaseSightRange && AI->LineOfSightTo(Player);
		if (!Patrol.bWasChasing || bCanSee)
		{
			// Chase just started, or the Warden still sees the player.
			Patrol.bWasChasing = true;
			Patrol.LastSeenTime = Now;
		}

		const bool bTooFar = Dist > WKPolish::ChaseLoseDistance;
		const bool bLostSight = Now - Patrol.LastSeenTime > WKPolish::ChaseLoseSightTime;
		if (!bTooFar && !bLostSight) continue;

		// Give up: stop chasing, stop looking for a moment, then go back to the patrol route.
		StopChase(Patrol);
		if (UPawnSensingComponent* Sensing = Warden->FindComponentByClass<UPawnSensingComponent>())
		{
			Sensing->SetSensingUpdatesEnabled(false);
		}
		Patrol.ReaggroCooldown = WKPolish::ReaggroCooldown;
		Patrol.NoiseCooldown = WKPolish::ReaggroCooldown;
	}
}

void AWKPolishManager::SetupWardens()
{
	TArray<APawn*> Wardens;
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		if (WKPolish::IsBlueprintNamed(*It, TEXT("BP_Warden")))
		{
			Wardens.Add(*It);
		}
	}
	if (Wardens.Num() == 0) return;

	// Each patrol point belongs to the nearest Warden (by start position).
	TArray<TArray<ATargetPoint*>> PointsPerWarden;
	PointsPerWarden.SetNum(Wardens.Num());
	for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
	{
		int32 Best = 0;
		double BestDist = TNumericLimits<double>::Max();
		for (int32 w = 0; w < Wardens.Num(); ++w)
		{
			const double D = FVector::DistSquared2D(It->GetActorLocation(), Wardens[w]->GetActorLocation());
			if (D < BestDist) { BestDist = D; Best = w; }
		}
		PointsPerWarden[Best].Add(*It);
	}

	for (int32 w = 0; w < Wardens.Num(); ++w)
	{
		TArray<ATargetPoint*>& Points = PointsPerWarden[w];
		if (Points.Num() < 2) Points.Reset(); // patrol needs at least 2 points; Warden is still tracked

		// Walk the points in a loop around the Warden's start.
		const FVector Center = Wardens[w]->GetActorLocation();
		Points.Sort([&Center](const ATargetPoint& A, const ATargetPoint& B)
		{
			const FVector DA = A.GetActorLocation() - Center;
			const FVector DB = B.GetActorLocation() - Center;
			return FMath::Atan2(DA.Y, DA.X) < FMath::Atan2(DB.Y, DB.X);
		});

		FWardenPatrol& Patrol = Patrols.AddDefaulted_GetRef();
		Patrol.Warden = Wardens[w];
		for (ATargetPoint* P : Points) Patrol.Points.Add(P);
	}
}

void AWKPolishManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickFootsteps(DeltaSeconds);
	TickTraps();
	BindInteractKey();
	TickChaseGiveUp(DeltaSeconds);
	TickPatrol(DeltaSeconds);
	TickDifficultyCap();
	TickMusic(DeltaSeconds);
	for (FWardenPatrol& Patrol : Patrols)
	{
		Patrol.NoiseCooldown = FMath::Max(0.f, Patrol.NoiseCooldown - DeltaSeconds);
	}
}

void AWKPolishManager::TickFootsteps(float DeltaSeconds)
{
	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!Player || FootstepSounds.Num() == 0) return;

	const UCharacterMovementComponent* Move = Player->GetCharacterMovement();
	const float Speed = Player->GetVelocity().Size2D();
	if (!Move || !Move->IsMovingOnGround() || Speed < 50.f)
	{
		// Standing still: the first step comes quickly once moving again.
		FootstepTimer = WKPolish::FootstepMinInterval * 0.5f;
		return;
	}

	const float Interval = FMath::Clamp(WKPolish::FootstepStride / Speed, WKPolish::FootstepMinInterval, WKPolish::FootstepMaxInterval);
	FootstepTimer += DeltaSeconds;
	if (FootstepTimer < Interval) return;
	FootstepTimer = 0.f;

	const float HalfHeight = Player->GetCapsuleComponent() ? Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector Feet = Player->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
	const float Volume = Player->bIsCrouched ? WKPolish::FootstepCrouchVolume : WKPolish::FootstepVolume;
	USoundBase* Sound = FootstepSounds[FMath::RandRange(0, FootstepSounds.Num() - 1)];
	UGameplayStatics::PlaySoundAtLocation(this, Sound, Feet, Volume, FMath::FRandRange(0.9f, 1.1f));

	// Wardens hear footsteps: sprinting is loud, walking is quiet, crouching is silent.
	const float NoiseRadius = Player->bIsCrouched ? 0.f
		: (Speed > WKPolish::SprintSpeedThreshold ? WKPolish::NoiseRadiusSprint : WKPolish::NoiseRadiusWalk);
	AlertWardensToNoise(Feet, NoiseRadius);
}

void AWKPolishManager::TickTraps()
{
	for (int32 i = 0; i < Traps.Num(); ++i)
	{
		AActor* Trap = Traps[i].Get();
		bool bFound = false;
		const bool bArmed = WKPolish::ReadBool(Trap, TEXT("IsArmed"), bFound);
		if (!bFound) continue;
		if (TrapArmed[i] && !bArmed)
		{
			AWKBurst::Spawn(GetWorld(), Trap->GetActorLocation() + FVector(0.f, 0.f, 30.f), TrapMaterial,
				FLinearColor(1.f, 0.1f, 0.05f), 36, 550.f, 0.8f);
		}
		TrapArmed[i] = bArmed;
	}
}

void AWKPolishManager::HandleKeyDestroyed(AActor* DestroyedActor)
{
	UWorld* World = GetWorld();
	if (!World || World->bIsTearingDown || !DestroyedActor) return;
	AWKBurst::Spawn(World, DestroyedActor->GetActorLocation(), KeyMaterial,
		FLinearColor(1.f, 0.78f, 0.25f), 28, 450.f, 0.7f);
}

void AWKPolishManager::TickPatrol(float DeltaSeconds)
{
	for (FWardenPatrol& Patrol : Patrols)
	{
		APawn* Warden = Patrol.Warden.Get();
		AAIController* AI = Warden ? Cast<AAIController>(Warden->GetController()) : nullptr;
		if (!AI || Patrol.Points.Num() == 0) continue;

		// The Warden's own Blueprint is in charge while it chases or checks an alarm.
		bool bFound = false;
		const bool bChasing = WKPolish::ReadBool(Warden, TEXT("IsChasing"), bFound);
		const bool bInvestigating = WKPolish::ReadBool(Warden, TEXT("IsInvestigating"), bFound);
		if (bChasing || bInvestigating)
		{
			Patrol.bMoving = false;
			Patrol.IdleTime = 0.f;
			continue;
		}

		if (AI->GetMoveStatus() != EPathFollowingStatus::Idle)
		{
			continue; // walking to a patrol point (or finishing a Blueprint move)
		}

		if (Patrol.bMoving)
		{
			// Arrived (or the move ended): next point after a short wait.
			Patrol.bMoving = false;
			Patrol.IdleTime = 0.f;
			Patrol.Index = (Patrol.Index + 1) % Patrol.Points.Num();
		}

		Patrol.IdleTime += DeltaSeconds;
		if (Patrol.IdleTime < WKPolish::PatrolWaitAtPoint) continue;

		AActor* Target = Patrol.Points[Patrol.Index].Get();
		const EPathFollowingRequestResult::Type Result = Target
			? AI->MoveToActor(Target, WKPolish::PatrolAcceptRadius, true, true, false)
			: EPathFollowingRequestResult::Failed;

		if (Result == EPathFollowingRequestResult::RequestSuccessful)
		{
			Patrol.bMoving = true;
		}
		else
		{
			// Unreachable or already there: try the next point soon.
			Patrol.Index = (Patrol.Index + 1) % Patrol.Points.Num();
			Patrol.IdleTime = WKPolish::PatrolWaitAtPoint * 0.5f;
		}
	}
}
