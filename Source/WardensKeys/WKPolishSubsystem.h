// Warden's Keys - M3 polish: footsteps, key/trap burst VFX and Warden patrol.
// A world subsystem spawns AWKPolishManager in every game world, so no Blueprint
// or game-instance changes are needed.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/Actor.h"
#include "WKPolishSubsystem.generated.h"

class USoundBase;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
class UPointLightComponent;
class ACharacter;
class UAudioComponent;
class AWKSearchSpot;

UCLASS()
class WARDENSKEYS_API UWKPolishSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
};

/** Short burst of glowing bits plus a light flash. Destroys itself. */
UCLASS(NotPlaceable, Transient)
class WARDENSKEYS_API AWKBurst : public AActor
{
	GENERATED_BODY()

public:
	AWKBurst();
	virtual void Tick(float DeltaSeconds) override;

	static void Spawn(UWorld* World, const FVector& Location, UMaterialInterface* Material,
		const FLinearColor& LightColor, int32 Count, float Speed, float Lifetime);

private:
	void Start(UMaterialInterface* Material, const FLinearColor& LightColor, int32 Count, float Speed, float InLifetime);

	UPROPERTY()
	TObjectPtr<UStaticMesh> BitMesh;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Bits;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Flash;

	TArray<FVector> Velocities;
	float Age = 0.f;
	float Lifetime = 0.7f;
	float FlashIntensity = 0.f;
	float BitScale = 0.08f;
};

UCLASS(NotPlaceable, Transient)
class WARDENSKEYS_API AWKPolishManager : public AActor
{
	GENERATED_BODY()

public:
	AWKPolishManager();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	struct FWardenPatrol
	{
		TWeakObjectPtr<APawn> Warden;
		TArray<TWeakObjectPtr<AActor>> Points;
		int32 Index = 0;
		float IdleTime = 0.f;
		bool bMoving = false;
		float NoiseCooldown = 0.f;
		float LastSeenTime = 0.f;
		bool bWasChasing = false;
		float ReaggroCooldown = 0.f;
	};

	void SetupWardens();
	void TickFootsteps(float DeltaSeconds);
	void TickTraps();
	void TickPatrol(float DeltaSeconds);
	void ApplyTuning();
	void TickDifficultyCap();
	void TickMusic(float DeltaSeconds);
	void SetupSearchSpots();
	void BindInteractKey();
	void HandleInteract();
	void TickChaseGiveUp(float DeltaSeconds);
	void StopChase(FWardenPatrol& Patrol);
	static bool CallInvestigate(APawn* Warden, const FVector& Location);
	void AlertWardensToNoise(const FVector& Location, float Radius);

	UFUNCTION()
	void HandleKeyDestroyed(AActor* DestroyedActor);

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> FootstepSounds;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> KeyMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> TrapMaterial;

	float FootstepTimer = 0.f;

	UPROPERTY()
	TObjectPtr<UAudioComponent> CalmMusic;

	UPROPERTY()
	TObjectPtr<UAudioComponent> ChaseMusic;

	TArray<TWeakObjectPtr<AWKSearchSpot>> SearchSpots;
	bool bInteractBound = false;

	bool bChaseMusicOn = false;
	float NoChaseTime = 0.f;

	TArray<TWeakObjectPtr<AActor>> Traps;
	TArray<bool> TrapArmed;

	TArray<FWardenPatrol> Patrols;
};
