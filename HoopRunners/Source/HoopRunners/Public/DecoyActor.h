#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DecoyActor.generated.h"

class USceneComponent;
class UStaticMeshComponent;

// A stationary, continuously audible lure. Only its visual mesh bounces.
UCLASS(Blueprintable)
class HOOPRUNNERS_API ADecoyActor : public AActor
{
	GENERATED_BODY()

public:
	ADecoyActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Decoy", meta=(ClampMin="0.1"))
	float LifetimeSeconds = 10.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Decoy", meta=(ClampMin="0.0"))
	float NoiseRadius = 10000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Decoy", meta=(ClampMin="0.0"))
	float BounceHeight = 35.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Decoy", meta=(ClampMin="0.0"))
	float BouncesPerSecond = 2.0f;

	UFUNCTION(BlueprintPure, Category="Decoy")
	bool IsActive() const;

	UFUNCTION(BlueprintPure, Category="Decoy")
	bool CanBeHeardFrom(const FVector& ListenerLocation) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Decoy")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

private:
	UPROPERTY(VisibleAnywhere, Category="Decoy")
	TObjectPtr<USceneComponent> SceneRoot;

	float ExpirationTime = 0.0f;
	FVector BaseVisualLocation = FVector::ZeroVector;
};
