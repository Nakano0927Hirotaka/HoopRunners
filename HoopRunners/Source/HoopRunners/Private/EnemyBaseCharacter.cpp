#include "EnemyBaseCharacter.h"

#include "AIController.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "NoiseActor.h"
#include "UObject/UnrealType.h"
#if WITH_EDITOR
#include "Framework/Notifications/NotificationManager.h"
#include "Widgets/Notifications/SNotificationList.h"
#endif

namespace
{
	const FName EnemyBasePlayerTag(TEXT("Player"));
	const FName EnemyBaseCapturedTag(TEXT("Captured"));
	constexpr float EnemyBaseMoveRequestInterval = 0.35f;
	constexpr float PatrolArrivalDistance = 100.0f;
	constexpr float PlayerNoiseNotificationCooldown = 3.0f;
}

AEnemyBaseCharacter::AEnemyBaseCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
}

void AEnemyBaseCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEnemyBaseCharacter, PatrolChaseState);
}

void AEnemyBaseCharacter::OnRep_PatrolChaseState()
{
	OnPatrolChaseStateChanged(PatrolChaseState);
}

void AEnemyBaseCharacter::OnSharedStateChanged(EEnemyPatrolChaseState)
{
}

void AEnemyBaseCharacter::SetSharedState(EEnemyPatrolChaseState NewState)
{
	if (!HasAuthority()) return;
	const bool bChanged = PatrolChaseState != NewState;
	PatrolChaseState = NewState;
	if (bChanged)
	{
		ForceNetUpdate();
		OnPatrolChaseStateChanged(NewState);
	}
	// Called even when unchanged so a derived special state can return to patrol.
	OnSharedStateChanged(NewState);
}

void AEnemyBaseCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) return;
	if (!GetController()) SpawnDefaultController();
	GetCharacterMovement()->MaxWalkSpeed = PatrolSpeed;
	PlayerNoiseClass = LoadClass<AActor>(nullptr,
		TEXT("/Game/FirstPerson/Blueprints/BP_NoiseActor.BP_NoiseActor_C"));
	NextSenseTime = GetWorld()->GetTimeSeconds();
	EnterPatrol();
}

void AEnemyBaseCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bAutoRunSharedAI && HasAuthority() && GetWorld())
	{
		TickSharedAI(GetWorld()->GetTimeSeconds(), DeltaTime);
	}
}

void AEnemyBaseCharacter::TickSharedAI(float CurrentTime, float DeltaTime)
{
	if (!HasAuthority() || !GetWorld()) return;
	if (CurrentTime >= NextSenseTime)
	{
		NextSenseTime = CurrentTime + FMath::Max(SenseInterval, 0.05f);
		UpdateSenses(CurrentTime);
	}
	if (PatrolChaseState == EEnemyPatrolChaseState::Patrol)
	{
		TickPatrol(CurrentTime, DeltaTime);
	}
	else
	{
		TickChase(CurrentTime, DeltaTime);
	}
}

void AEnemyBaseCharacter::GatherPlayers(TArray<APawn*>& OutPlayers) const
{
	OutPlayers.Reset();
	const UWorld* World = GetWorld();
	if (!World) return;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* LocalController = It->Get())
		{
			if (APawn* Pawn = LocalController->GetPawn()) OutPlayers.AddUnique(Pawn);
		}
	}
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		if (It->ActorHasTag(EnemyBasePlayerTag)) OutPlayers.AddUnique(*It);
	}
}

bool AEnemyBaseCharacter::IsAvailablePlayer(const APawn* Player) const
{
	return IsValid(Player) && Player != this && !Player->ActorHasTag(EnemyBaseCapturedTag);
}

APawn* AEnemyBaseCharacter::FindNearestVisiblePlayer(FVector& OutLocation) const
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;
	FVector EyeLocation;
	FRotator EyeRotation;
	GetActorEyesViewPoint(EyeLocation, EyeRotation);
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(SightHalfAngleDegrees));
	float BestDistanceSquared = TNumericLimits<float>::Max();
	APawn* BestPlayer = nullptr;
	TArray<APawn*> Players;
	GatherPlayers(Players);
	for (APawn* Player : Players)
	{
		if (!IsAvailablePlayer(Player)) continue;
		const FVector TargetLocation = Player->GetPawnViewLocation();
		const FVector ToTarget = TargetLocation - EyeLocation;
		const float DistanceSquared = ToTarget.SizeSquared();
		if (DistanceSquared <= SMALL_NUMBER || DistanceSquared > FMath::Square(SightRange)
			|| FVector::DotProduct(GetActorForwardVector(), ToTarget.GetSafeNormal()) < MinDot)
		{
			continue;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(SharedEnemySight), false, this);
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, EyeLocation, TargetLocation, ECC_Visibility, Params)
			&& Hit.GetActor() != Player)
		{
			continue;
		}
		if (DistanceSquared < BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			BestPlayer = Player;
			OutLocation = TargetLocation;
		}
	}
	return BestPlayer;
}

APawn* AEnemyBaseCharacter::FindNearestPlayer() const
{
	TArray<APawn*> Players;
	GatherPlayers(Players);
	APawn* BestPlayer = nullptr;
	float BestDistanceSquared = TNumericLimits<float>::Max();
	for (APawn* Player : Players)
	{
		if (!IsAvailablePlayer(Player)) continue;
		const float DistanceSquared = FVector::DistSquared(GetActorLocation(), Player->GetActorLocation());
		if (DistanceSquared < BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			BestPlayer = Player;
		}
	}
	return BestPlayer;
}

bool AEnemyBaseCharacter::ShouldIgnoreNoise(const AActor* Noise) const
{
	return !IsValid(Noise) || Noise->GetOwner() == this;
}

AActor* AEnemyBaseCharacter::FindBestAudibleNoise()
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;
	for (auto It = HeardNoises.CreateIterator(); It; ++It)
	{
		if (!It->IsValid()) It.RemoveCurrent();
	}
	AActor* BestNoise = nullptr;
	float BestRemainingTime = 0.0f;
	TArray<TWeakObjectPtr<AActor>> NewlyHeard;
	auto ConsiderNoise = [this, &BestNoise, &BestRemainingTime, &NewlyHeard](AActor* Noise,
		float Radius, float RemainingTime)
	{
		if (ShouldIgnoreNoise(Noise) || HeardNoises.Contains(TWeakObjectPtr<AActor>(Noise))
			|| RemainingTime <= 0.0f || Radius <= 0.0f
			|| FVector::DistSquared(GetActorLocation(), Noise->GetActorLocation()) > FMath::Square(Radius))
		{
			return;
		}
		if (IsPlayerNoise(Noise) && Noise->GetGameTimeSinceCreation() > PlayerNoiseMaxAgeSeconds)
		{
			return;
		}
		NewlyHeard.Add(Noise);
		if (RemainingTime > BestRemainingTime)
		{
			BestRemainingTime = RemainingTime;
			BestNoise = Noise;
		}
	};
	for (TActorIterator<ANoiseActor> It(World); It; ++It)
	{
		ANoiseActor* Noise = *It;
		if (IsValid(Noise)) ConsiderNoise(Noise, Noise->Radius, Noise->GetRemainingDuration());
	}
	// Existing player footsteps use a Blueprint AActor rather than ANoiseActor.
	if (PlayerNoiseClass)
	{
		const FNumericProperty* RadiusProperty = FindFProperty<FNumericProperty>(
			PlayerNoiseClass.Get(), TEXT("Radius"));
		const FNumericProperty* DurationProperty = FindFProperty<FNumericProperty>(
			PlayerNoiseClass.Get(), TEXT("Duration"));
		for (TActorIterator<AActor> It(World, PlayerNoiseClass.Get()); It; ++It)
		{
			AActor* Noise = *It;
			float Radius = RadiusProperty ? static_cast<float>(RadiusProperty->GetFloatingPointPropertyValue(
				RadiusProperty->ContainerPtrToValuePtr<void>(Noise))) : 0.0f;
			if (const USphereComponent* Range = Noise->FindComponentByClass<USphereComponent>())
			{
				Radius = Range->GetScaledSphereRadius();
			}
			const float Duration = DurationProperty ? static_cast<float>(
				DurationProperty->GetFloatingPointPropertyValue(
					DurationProperty->ContainerPtrToValuePtr<void>(Noise))) : 0.0f;
			ConsiderNoise(Noise, Radius, Duration - Noise->GetGameTimeSinceCreation());
		}
	}
	for (const TWeakObjectPtr<AActor>& Noise : NewlyHeard) HeardNoises.Add(Noise);
	return BestNoise;
}

bool AEnemyBaseCharacter::IsPlayerNoise(const AActor* Noise) const
{
	if (!IsValid(Noise)) return false;
	if (PlayerNoiseClass && Noise->IsA(PlayerNoiseClass.Get())) return true;
	const APawn* SourcePawn = Noise->GetInstigator();
	if (!SourcePawn) SourcePawn = Cast<APawn>(Noise->GetOwner());
	return SourcePawn && (SourcePawn->IsPlayerControlled() || SourcePawn->ActorHasTag(EnemyBasePlayerTag));
}

void AEnemyBaseCharacter::NotifyPlayerNoiseDetected(AActor* Noise, float CurrentTime)
{
	if (!IsPlayerNoise(Noise) || LastNotifiedPlayerNoise.Get() == Noise
		|| CurrentTime < NextPlayerNoiseNotificationTime)
	{
		return;
	}
	LastNotifiedPlayerNoise = Noise;
	NextPlayerNoiseNotificationTime = CurrentTime + PlayerNoiseNotificationCooldown;
	UE_LOG(LogTemp, Display, TEXT("%s detected player noise from %s at %s"),
		*GetName(), *Noise->GetName(), *Noise->GetActorLocation().ToCompactString());
#if WITH_EDITOR
	if (GIsEditor && !IsRunningCommandlet())
	{
		FNotificationInfo Info(FText::FromString(FString::Printf(
			TEXT("%s: プレイヤーの騒音を検知"), *GetName())));
		Info.ExpireDuration = 3.0f;
		Info.bUseThrobber = false;
		Info.bUseSuccessFailIcons = false;
		Info.bUseLargeFont = false;
		FSlateNotificationManager::Get().AddNotification(Info);
	}
#endif
}

void AEnemyBaseCharacter::UpdateSenses(float CurrentTime)
{
	AActor* AudibleNoise = FindBestAudibleNoise();
	if (AudibleNoise) NotifyPlayerNoiseDetected(AudibleNoise, CurrentTime);
	FVector VisibleLocation = FVector::ZeroVector;
	if (APawn* VisiblePlayer = FindNearestVisiblePlayer(VisibleLocation))
	{
		const bool bNewTarget = PatrolChaseState != EEnemyPatrolChaseState::Chase
			|| CurrentTarget.Get() != VisiblePlayer;
		CurrentTarget = VisiblePlayer;
		CurrentNoise.Reset();
		LastKnownLocation = VisibleLocation;
		LastStimulusTime = CurrentTime;
		bHasPatrolTarget = false;
		bWaitingAtPatrolPoint = false;
		SetSharedState(EEnemyPatrolChaseState::Chase);
		GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed;
		RequestMove(LastKnownLocation, CurrentTime, bNewTarget);
		return;
	}
	CurrentTarget.Reset();
	if (AActor* Noise = AudibleNoise)
	{
		const bool bNewNoise = PatrolChaseState != EEnemyPatrolChaseState::Chase
			|| CurrentNoise.Get() != Noise;
		CurrentNoise = Noise;
		LastKnownLocation = Noise->GetActorLocation();
		LastStimulusTime = CurrentTime;
		bHasPatrolTarget = false;
		bWaitingAtPatrolPoint = false;
		SetSharedState(EEnemyPatrolChaseState::Chase);
		GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed;
		RequestMove(LastKnownLocation, CurrentTime, bNewNoise);
		return;
	}
	if (PatrolChaseState == EEnemyPatrolChaseState::Chase
		&& CurrentTime - LastStimulusTime >= LoseSightChaseDuration)
	{
		EnterPatrol();
	}
}

void AEnemyBaseCharacter::EnterPatrol()
{
	if (!HasAuthority() || !GetWorld()) return;
	CurrentTarget.Reset();
	CurrentNoise.Reset();
	bHasPatrolTarget = false;
	bWaitingAtPatrolPoint = false;
	SetSharedState(EEnemyPatrolChaseState::Patrol);
	GetCharacterMovement()->MaxWalkSpeed = PatrolSpeed;
	if (AAIController* LocalController = Cast<AAIController>(GetController())) LocalController->StopMovement();
	NextPatrolActionTime = GetWorld()->GetTimeSeconds();
}

void AEnemyBaseCharacter::ChoosePatrolPoint(float CurrentTime)
{
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Point;
	if (!Navigation || !Navigation->GetRandomReachablePointInRadius(
		GetActorLocation(), PatrolRadius, Point))
	{
		NextPatrolActionTime = CurrentTime + 1.0f;
		return;
	}
	CurrentPatrolLocation = Point.Location;
	bHasPatrolTarget = RequestMove(CurrentPatrolLocation, CurrentTime, true);
	if (!bHasPatrolTarget) NextPatrolActionTime = CurrentTime + 0.5f;
}

void AEnemyBaseCharacter::TickPatrol(float CurrentTime, float DeltaTime)
{
	if (bWaitingAtPatrolPoint)
	{
		AddActorWorldRotation(FRotator(0.0f, 90.0f * DeltaTime, 0.0f));
		if (CurrentTime >= NextPatrolActionTime)
		{
			bWaitingAtPatrolPoint = false;
			ChoosePatrolPoint(CurrentTime);
		}
		return;
	}
	if (!bHasPatrolTarget)
	{
		if (CurrentTime >= NextPatrolActionTime) ChoosePatrolPoint(CurrentTime);
		return;
	}
	if (FVector::DistSquared(GetActorLocation(), CurrentPatrolLocation)
		<= FMath::Square(PatrolArrivalDistance))
	{
		if (AAIController* LocalController = Cast<AAIController>(GetController())) LocalController->StopMovement();
		bHasPatrolTarget = false;
		bWaitingAtPatrolPoint = true;
		NextPatrolActionTime = CurrentTime + FMath::FRandRange(
			FMath::Min(PatrolWaitMin, PatrolWaitMax), FMath::Max(PatrolWaitMin, PatrolWaitMax));
		return;
	}
	if (AAIController* LocalController = Cast<AAIController>(GetController()))
	{
		if (LocalController->GetMoveStatus() == EPathFollowingStatus::Idle && CurrentTime >= NextMoveTime)
		{
			bHasPatrolTarget = false;
			NextPatrolActionTime = CurrentTime + 0.25f;
		}
	}
}

void AEnemyBaseCharacter::TickChase(float CurrentTime, float DeltaTime)
{
	if (CurrentTime - LastStimulusTime >= LoseSightChaseDuration)
	{
		EnterPatrol();
		return;
	}
	if (CurrentNoise.IsValid()
		&& FVector::DistSquared(GetActorLocation(), CurrentNoise->GetActorLocation())
			<= FMath::Square(NoiseArrivalDistance))
	{
		CurrentNoise.Reset();
		if (AAIController* LocalController = Cast<AAIController>(GetController())) LocalController->StopMovement();
	}
	if (!CurrentTarget.IsValid() && !CurrentNoise.IsValid()
		&& FVector::DistSquared(GetActorLocation(), LastKnownLocation)
			<= FMath::Square(NoiseArrivalDistance))
	{
		AddActorWorldRotation(FRotator(0.0f, SearchTurnDegreesPerSecond * DeltaTime, 0.0f));
		return;
	}
	RequestMove(LastKnownLocation, CurrentTime);
}

bool AEnemyBaseCharacter::RequestMove(const FVector& Destination, float CurrentTime, bool bForce)
{
	if (!bForce && CurrentTime < NextMoveTime) return true;
	NextMoveTime = CurrentTime + EnemyBaseMoveRequestInterval;
	AAIController* LocalController = Cast<AAIController>(GetController());
	return LocalController && LocalController->MoveToLocation(Destination, PatrolArrivalDistance)
		!= EPathFollowingRequestResult::Failed;
}
