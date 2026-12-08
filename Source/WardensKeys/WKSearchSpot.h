// Warden's Keys - searchable furniture (locker, nightstand, crate). Keys are hidden inside
// some of them; the player presses E to search (M2 feedback: make the player search for keys).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WKSearchSpot.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UPointLightComponent;
class UStaticMesh;
class UMaterialInterface;
class USoundBase;

UENUM()
enum class EWKSearchStyle : uint8 { Locker, Nightstand, Crate };

UCLASS(NotPlaceable, Transient)
class WARDENSKEYS_API AWKSearchSpot : public AActor
{
	GENERATED_BODY()

public:
	AWKSearchSpot();
	virtual void Tick(float DeltaSeconds) override;

	/** Builds the furniture. HiddenKey (may be null) is hidden until the spot is searched. */
	void Init(EWKSearchStyle InStyle, AActor* InHiddenKey);

	bool CanSearch() const { return !bSearched && !bSearching; }
	void StartSearch();

	static constexpr float InteractRange = 200.f;
	static constexpr float SearchTime = 1.0f;

private:
	void FinishSearch();
	void SetPrompt(const FString& Text);
	UStaticMeshComponent* AddBox(FName Name, const FVector& Size, const FVector& Center, const FLinearColor& Color);

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Door;

	UPROPERTY()
	TObjectPtr<UTextRenderComponent> Prompt;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY()
	TObjectPtr<USoundBase> SearchSound;

	TWeakObjectPtr<AActor> HiddenKey;
	EWKSearchStyle Style = EWKSearchStyle::Crate;
	FVector DoorClosedLocation = FVector::ZeroVector;
	FVector DoorOpenOffset = FVector::ZeroVector;
	float Height = 100.f;
	bool bSearched = false;
	bool bSearching = false;
	float SearchProgress = 0.f;
	float MessageTime = 0.f;
};
