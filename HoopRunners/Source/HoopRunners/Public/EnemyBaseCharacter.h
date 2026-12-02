#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EnemyBaseCharacter.generated.h"

class APawn;

UENUM(BlueprintType)
enum class EEnemyPatrolChaseState : uint8
{
	Patrol,
	Chase
};

// Shared server-authoritative patrol, sight and noise pursuit for enemy variants.
// Derived enemies can suspend this loop while running their own special ability.
UCLASS(Abstract, Blueprintable)
class HOOPRUNNERS_API AEnemyBaseCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemyBaseCharacter();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintPure, Category="AI")
	EEnemyPatrolChaseState GetPatrolChaseState() const { return PatrolChaseState; }

	// Retained for native users of the former main-enemy patrol fields.
	bool bHasPatrolTarget = false;
	FVector CurrentPatrolLocation = FVector::ZeroVector;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Movement", meta=(ClampMin="0.0"))
	float PatrolSpeed = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Movement", meta=(ClampMin="0.0"))
	float ChaseSpeed = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Vision", meta=(ClampMin="0.0"))
	float SightRange = 5000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Vision", meta=(ClampMin="1.0", ClampMax="89.0"))
	float SightHalfAngleDegrees = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Vision", meta=(ClampMin="0.05"))
	float SenseInterval = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Patrol", meta=(ClampMin="0.0"))
	float PatrolRadius = 3000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Patrol", meta=(ClampMin="0.0"))
	float PatrolWaitMin = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Patrol", meta=(ClampMin="0.0"))
	float PatrolWaitMax = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Chase", meta=(ClampMin="0.0"))
	float LoseSightChaseDuration = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Chase", meta=(ClampMin="0.0"))
	float SearchTurnDegreesPerSecond = 120.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Noise", meta=(ClampMin="0.0"))
	float NoiseArrivalDistance = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Noise", meta=(ClampMin="0.0"))
	float PlayerNoiseMaxAgeSeconds = 1.0f;

	UPROPERTY(ReplicatedUsing=OnRep_PatrolChaseState, VisibleAnywhere, BlueprintReadOnly, Category="AI")
	EEnemyPatrolChaseState PatrolChaseState = EEnemyPatrolChaseState::Patrol;

	UFUNCTION(BlueprintImplementableEvent, Category="AI")
	void OnPatrolChaseStateChanged(EEnemyPatrolChaseState NewState);

	// Variant hooks. The main enemy maps these two states to its four-state API.
	virtual void OnSharedStateChanged(EEnemyPatrolChaseState NewState);
	virtual bool IsAvailablePlayer(const APawn* Player) const;
	virtual bool ShouldIgnoreNoise(const AActor* Noise) const;
	virtual void NotifyPlayerNoiseDetected(AActor* Noise, float CurrentTime);

	virtual void TickSharedAI(float CurrentTime, float DeltaTime);
	void SetSharedState(EEnemyPatrolChaseState NewState);
	void EnterPatrol();
	void GatherPlayers(TArray<APawn*>& OutPlayers) const;
	virtual APawn* FindNearestPlayer() const;
	virtual APawn* FindNearestVisiblePlayer(FVector& OutLocation) const;
	virtual AActor* FindBestAudibleNoise();
	virtual void UpdateSenses(float CurrentTime);
	virtual void ChoosePatrolPoint(float CurrentTime);
	virtual void TickPatrol(float CurrentTime, float DeltaTime);
	virtual void TickChase(float CurrentTime, float DeltaTime);
	virtual bool RequestMove(const FVector& Destination, float CurrentTime, bool bForce = false);

	TWeakObjectPtr<APawn> CurrentTarget;
	TWeakObjectPtr<AActor> CurrentNoise;
	FVector LastKnownLocation = FVector::ZeroVector;
	float LastStimulusTime = 0.0f;
	float NextSenseTime = 0.0f;
	float NextMoveTime = 0.0f;
	float NextPatrolActionTime = 0.0f;
	bool bWaitingAtPatrolPoint = false;
	bool bAutoRunSharedAI = true;

private:
	UFUNCTION()
	void OnRep_PatrolChaseState();
	bool IsPlayerNoise(const AActor* Noise) const;

	TSet<TWeakObjectPtr<AActor>> HeardNoises;
	TWeakObjectPtr<AActor> LastNotifiedPlayerNoise;
	UPROPERTY(Transient)
	TSubclassOf<AActor> PlayerNoiseClass;
	float NextPlayerNoiseNotificationTime = 0.0f;
};
