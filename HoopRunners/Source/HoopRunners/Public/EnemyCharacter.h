#pragma once

#include "CoreMinimal.h"
#include "EnemyBaseCharacter.h"
#include "EnemyCharacter.generated.h"

class ANoiseActor;
class ADecoyActor;
class APawn;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;

UENUM(BlueprintType)
enum class EEnemyState : uint8
{
	Patrol,
	Chase,
	FullChase,
	Stun
};

// Server-authoritative main enemy. Clients receive movement and the visible state.
UCLASS(Blueprintable)
class HOOPRUNNERS_API AEnemyCharacter : public AEnemyBaseCharacter
{
	GENERATED_BODY()

public:
	AEnemyCharacter();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintPure, Category="AI")
	EEnemyState GetEnemyState() const { return CurrentState; }

	UFUNCTION(BlueprintCallable, Category="AI")
	void ApplyEMP(float StunDuration = 5.0f);

	// Call from a server-side game event when full chase should start early.
	UFUNCTION(BlueprintCallable, Category="AI")
	void StartFullChase();

	// The rescue event can make a captured player targetable again.
	UFUNCTION(BlueprintCallable, Category="AI|Capture")
	void ReleaseCapturedPlayer(APawn* Player);

	// Call from the server-side gem pickup event if it does not update PlayerState.Jewly.
	UFUNCTION(BlueprintCallable, Category="AI|Full Chase")
	void NotifyGemCollected();

	// The future enemy-room event can call this once at its chosen spawn point.
	UFUNCTION(BlueprintCallable, Category="AI|Spawn", meta=(WorldContext="WorldContextObject"))
	static AEnemyCharacter* SpawnAdditionalMainEnemy(
		UObject* WorldContextObject, TSubclassOf<AEnemyCharacter> EnemyClass,
		const FTransform& SpawnTransform);

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnSharedStateChanged(EEnemyPatrolChaseState NewState) override;
	virtual bool ShouldIgnoreNoise(const AActor* Noise) const override;

	// Kept for Blueprint component references; server sight decisions use explicit traces.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="AI|Vision")
	TObjectPtr<UAIPerceptionComponent> AIPerception;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Capture", meta=(ClampMin="0.0"))
	float CaptureDistance = 200.0f;

	UPROPERTY(EditAnywhere, Category="AI|Capture")
	FVector CageLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category="AI|Capture")
	TObjectPtr<AActor> CageActor;

	// At three minutes, enter full chase only if nobody has collected a gem.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Full Chase", meta=(ClampMin="0.0"))
	float NoGemFullChaseDelaySeconds = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Noise", meta=(ClampMin="0.0"))
	float EmittedNoiseRadius = 1200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Noise", meta=(ClampMin="0.0"))
	float EmittedNoiseDuration = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Noise", meta=(ClampMin="0.05"))
	float EmittedNoiseInterval = 0.5f;

	UPROPERTY(ReplicatedUsing=OnRep_CurrentState, VisibleAnywhere, BlueprintReadOnly, Category="AI")
	EEnemyState CurrentState = EEnemyState::Patrol;

	UFUNCTION()
	void OnRep_CurrentState();

	UFUNCTION(BlueprintImplementableEvent, Category="AI")
	void OnEnemyStateChanged(EEnemyState NewState);

	// Retained for existing Blueprint overlap bindings; distance is checked here too.
	UFUNCTION()
	void OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep,
		const FHitResult& SweepResult);

	UFUNCTION()
	void OnGemOverlap(AActor* GemActor, AActor* OtherActor);

	UFUNCTION()
	void OnCageEndOverlap(AActor* Cage, AActor* OtherActor);

private:
	void SetState(EEnemyState NewState);
	ADecoyActor* FindBestActiveDecoy() const;
	bool FollowDecoy(float CurrentTime);
	void UpdateGemCollection();
	void RegisterGemActor(AActor* Actor);
	void OnActorSpawned(AActor* Actor);
	void TickFullChase(float CurrentTime);
	void TryCaptureNearbyPlayer();
	void CapturePlayer(APawn* Player);
	void EmitChaseNoise(float CurrentTime);
	void EndStun();

	TWeakObjectPtr<ADecoyActor> CurrentDecoy;
	bool bFollowingDecoy = false;
	TSet<TWeakObjectPtr<AActor>> ObservedGems;
	TWeakObjectPtr<AActor> BoundCageActor;
	UPROPERTY(Transient)
	TSubclassOf<AActor> GemPickupClass;
	FDelegateHandle GemSpawnHandle;
	float NextNoiseTime = 0.0f;
	float NextFlankSwitchTime = 0.0f;
	bool bAnyGemCollected = false;
	bool bResumeFullChaseAfterStun = false;
	bool bFlankLeft = false;
	FTimerHandle StunTimerHandle;
};
