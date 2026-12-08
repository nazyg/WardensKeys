#include "WKSearchSpot.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AWKSearchSpot::AWKSearchSpot()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Prompt = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Prompt"));
	Prompt->SetupAttachment(RootComponent);
	Prompt->SetHorizontalAlignment(EHTA_Center);
	Prompt->SetVerticalAlignment(EVRTA_TextCenter);
	Prompt->SetWorldSize(22.f);
	Prompt->SetTextRenderColor(FColor(255, 230, 160));
	Prompt->SetHiddenInGame(true);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(1.5f);
	Glow->SetAttenuationRadius(250.f);
	Glow->SetLightColor(FLinearColor(1.f, 0.8f, 0.55f));
	Glow->SetCastShadows(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	CubeMesh = Cube.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	BaseMaterial = Mat.Object;
}

UStaticMeshComponent* AWKSearchSpot::AddBox(FName Name, const FVector& Size, const FVector& Center, const FLinearColor& Color)
{
	UStaticMeshComponent* Box = NewObject<UStaticMeshComponent>(this, Name);
	Box->SetStaticMesh(CubeMesh);
	Box->SetupAttachment(RootComponent);
	Box->SetRelativeLocation(Center);
	Box->SetRelativeScale3D(Size / 100.f); // engine cube is 100 cm
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Box->SetCanEverAffectNavigation(false);
	Box->RegisterComponent();
	if (BaseMaterial)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		Box->SetMaterial(0, MID);
	}
	return Box;
}

void AWKSearchSpot::Init(EWKSearchStyle InStyle, AActor* InHiddenKey)
{
	Style = InStyle;
	HiddenKey = InHiddenKey;
	SearchSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/GAME3020/Audio/SFX_Footstep_02.SFX_Footstep_02"));

	const FLinearColor Wood(0.23f, 0.13f, 0.07f);
	const FLinearColor DarkWood(0.12f, 0.07f, 0.04f);
	const FLinearColor Metal(0.18f, 0.22f, 0.26f);
	const FLinearColor DarkMetal(0.08f, 0.1f, 0.12f);

	// Local +X is the front (the side the player opens).
	switch (Style)
	{
	case EWKSearchStyle::Locker:
		Height = 200.f;
		AddBox(TEXT("Body"), FVector(55, 70, 200), FVector(0, 0, 100), Metal);
		Door = AddBox(TEXT("Door"), FVector(4, 66, 192), FVector(29, 0, 100), DarkMetal);
		DoorOpenOffset = FVector(25, 55, 0);
		break;
	case EWKSearchStyle::Nightstand:
		Height = 65.f;
		AddBox(TEXT("Body"), FVector(45, 50, 60), FVector(0, 0, 30), Wood);
		AddBox(TEXT("Top"), FVector(50, 55, 5), FVector(0, 0, 62), DarkWood);
		Door = AddBox(TEXT("Drawer"), FVector(40, 44, 18), FVector(4, 0, 44), DarkWood);
		DoorOpenOffset = FVector(30, 0, 0);
		break;
	default:
		Height = 75.f;
		AddBox(TEXT("Body"), FVector(90, 70, 65), FVector(0, 0, 32), Wood);
		Door = AddBox(TEXT("Lid"), FVector(92, 72, 8), FVector(0, 0, 69), DarkWood);
		DoorOpenOffset = FVector(-30, 0, 35);
		break;
	}
	DoorClosedLocation = Door->GetRelativeLocation();
	Prompt->SetRelativeLocation(FVector(0, 0, Height + 35.f));
	Glow->SetRelativeLocation(FVector(60, 0, Height + 40.f));

	if (AActor* Key = HiddenKey.Get())
	{
		Key->SetActorHiddenInGame(true);
		Key->SetActorEnableCollision(false);
	}
}

void AWKSearchSpot::SetPrompt(const FString& Text)
{
	Prompt->SetText(FText::FromString(Text));
	Prompt->SetHiddenInGame(Text.IsEmpty());
}

void AWKSearchSpot::StartSearch()
{
	if (!CanSearch()) return;
	bSearching = true;
	SearchProgress = 0.f;
	if (SearchSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SearchSound, GetActorLocation(), 0.6f, 0.6f);
	}
}

void AWKSearchSpot::FinishSearch()
{
	bSearching = false;
	bSearched = true;
	Door->SetRelativeLocation(DoorClosedLocation + DoorOpenOffset);
	Glow->SetIntensity(0.3f);

	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	AActor* Key = HiddenKey.Get();
	if (Key && Player)
	{
		// Hand the key straight to the player: moving it onto them fires its own pickup overlap.
		Key->SetActorHiddenInGame(false);
		Key->SetActorEnableCollision(true);
		Key->SetActorLocation(Player->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		SetPrompt(TEXT("Found a key!"));
	}
	else
	{
		SetPrompt(TEXT("Empty"));
	}
	MessageTime = 1.5f;
}

void AWKSearchSpot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);
	if (!Player) return;
	const float Dist = FVector::Dist2D(Player->GetActorLocation(), GetActorLocation());

	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const FRotator Face = UKismetMathLibrary::FindLookAtRotation(Prompt->GetComponentLocation(), Cam->GetCameraLocation());
		Prompt->SetWorldRotation(FRotator(0.f, Face.Yaw, 0.f));
	}

	if (MessageTime > 0.f)
	{
		MessageTime -= DeltaSeconds;
		if (MessageTime <= 0.f) SetPrompt(FString());
		return;
	}

	if (bSearching)
	{
		if (Dist > InteractRange * 1.4f)
		{
			bSearching = false; // walked away
			SetPrompt(FString());
			return;
		}
		SearchProgress += DeltaSeconds;
		const int32 Dots = 1 + static_cast<int32>(SearchProgress * 6.f) % 3;
		SetPrompt(FString(TEXT("Searching")) + FString::ChrN(Dots, TEXT('.')));
		// Door rattles open while searching.
		Door->SetRelativeLocation(DoorClosedLocation + DoorOpenOffset * FMath::Clamp(SearchProgress / SearchTime, 0.f, 1.f) * 0.5f);
		if (SearchProgress >= SearchTime) FinishSearch();
		return;
	}

	if (bSearched)
	{
		SetPrompt(FString());
		return;
	}
	SetPrompt(Dist <= InteractRange ? TEXT("[E] Search") : FString());
}
