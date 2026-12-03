#include "EnemyCharacter.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "NoiseActor.h"
#include "DecoyActor.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "UObject/UnrealType.h"

namespace
{
	const FName EnemyCharacterCapturedTag(TEXT("Captured"));
	const FName GemCollectedTag(TEXT("AnyGemCollected"));
	const FName GemCountProperty(TEXT("Jewly"));
	constexpr float FlankSideDistance = 400.0f;
	constexpr float FlankBehindDistance = 300.0f;
}

AEnemyCharacter::AEnemyCharacter()
{
	bAutoRunSharedAI = false;

	// Keep the inherited components used by BP_EnemyCharacter.
	AIPerception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerception"));
	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 5000.0f;
	SightConfig->LoseSightRadius = 5000.0f;
	SightConfig->PeripheralVisionAngleDegrees = 30.0f;
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
	AIPerception->ConfigureSense(*SightConfig);
	AIPerception->SetDominantSense(SightConfig->GetSenseImplementation());
	GetCapsuleComponent()->OnComponentBeginOverlap.AddDynamic(this, &AEnemyCharacter::OnOverlapBegin);
}

void AEnemyCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	if (!HasAuthority())
	{
		// Suppress inherited Blueprint tick and overlap gameplay on simulated clients.
		SetActorTickEnabled(false);
		GetCapsuleComponent()->SetGenerateOverlapEvents(false);
		return;
	}
	SetReplicates(true);
	SetReplicateMovement(true);
}

void AEnemyCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AEnemyCharacter, CurrentState);
}

void AEnemyCharacter::OnRep_CurrentState()
{
	OnEnemyStateChanged(CurrentState);
}

void AEnemyCharacter::SetState(EEnemyState NewState)
{
	if (!HasAuthority() || CurrentState == NewState) return;
	if (NewState == EEnemyState::Chase || NewState == EEnemyState::FullChase)
	{
		if (CurrentState != EEnemyState::Chase && CurrentState != EEnemyState::FullChase)
		{
			NextNoiseTime = GetWorld()->GetTimeSeconds();
		}
	}
	CurrentState = NewState;
	ForceNetUpdate();
	OnEnemyStateChanged(NewState);
}

void AEnemyCharacter::OnSharedStateChanged(EEnemyPatrolChaseState NewState)
{
	if (CurrentState == EEnemyState::FullChase) return;
	SetState(NewState == EEnemyPatrolChaseState::Patrol
		? EEnemyState::Patrol : EEnemyState::Chase);
}

bool AEnemyCharacter::ShouldIgnoreNoise(const AActor* Noise) const
{
	if (Super::ShouldIgnoreNoise(Noise)) return true;
	if (const ANoiseActor* Pulse = Cast<ANoiseActor>(Noise))
	{
		if (Pulse->bFromMainEnemy) return true;
	}
	return Noise->GetOwner() && Noise->GetOwner()->IsA<AEnemyCharacter>();
}

void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();
	// Existing BP_EnemyCharacter assets have a mesh but no animation class.
	// Apply the shared locomotion AnimBP on both server and simulated clients.
	if (USkeletalMeshComponent* CharacterMesh = GetMesh())
	{
		if (!CharacterMesh->GetSkeletalMeshAsset())
		{
			static USkeletalMesh* DefaultMesh = LoadObject<USkeletalMesh>(nullptr,
				TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
			if (DefaultMesh) CharacterMesh->SetSkeletalMeshAsset(DefaultMesh);
		}
		if (!CharacterMesh->GetAnimClass())
		{
			static UClass* DefaultAnimClass = LoadClass<UAnimInstance>(nullptr,
				TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C"));
			if (DefaultAnimClass)
			{
				CharacterMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
				CharacterMesh->SetAnimInstanceClass(DefaultAnimClass);
			}
		}
	}
	AIPerception->SetComponentTickEnabled(false);
	if (!HasAuthority()) return;

	GemPickupClass = LoadClass<AActor>(nullptr, TEXT("/Game/Jewelry/Jewly.Jewly_C"));
	if (GemPickupClass)
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It) RegisterGemActor(*It);
		GemSpawnHandle = GetWorld()->AddOnActorSpawnedHandler(
			FOnActorSpawned::FDelegate::CreateUObject(this, &AEnemyCharacter::OnActorSpawned));
	}
	UpdateGemCollection();
}

void AEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (GemSpawnHandle.IsValid()) World->RemoveOnActorSpawnedHandler(GemSpawnHandle);
	}
	for (const TWeakObjectPtr<AActor>& Gem : ObservedGems)
	{
		if (Gem.IsValid()) Gem->OnActorBeginOverlap.RemoveDynamic(this, &AEnemyCharacter::OnGemOverlap);
	}
	if (BoundCageActor.IsValid())
	{
		BoundCageActor->OnActorEndOverlap.RemoveDynamic(this, &AEnemyCharacter::OnCageEndOverlap);
	}
	Super::EndPlay(EndPlayReason);
}

void AEnemyCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!HasAuthority() || !GetWorld()) return;

	const float CurrentTime = GetWorld()->GetTimeSeconds();
	UpdateGemCollection();
	if (CurrentState == EEnemyState::Stun) return;

	if (!bAnyGemCollected && CurrentTime >= NoGemFullChaseDelaySeconds
		&& CurrentState != EEnemyState::FullChase)
	{
		StartFullChase();
	}
	// A decoy takes precedence even over a visible player and full chase.
	if (FollowDecoy(CurrentTime))
	{
		if (CurrentState == EEnemyState::Chase || CurrentState == EEnemyState::FullChase)
		{
			EmitChaseNoise(CurrentTime);
		}
		return;
	}

	if (CurrentState == EEnemyState::FullChase)
	{
		if (CurrentTime >= NextSenseTime)
		{
			NextSenseTime = CurrentTime + FMath::Max(SenseInterval, 0.05f);
			if (AActor* Noise = FindBestAudibleNoise())
			{
				NotifyPlayerNoiseDetected(Noise, CurrentTime);
			}
		}
	}
	else
	{
		TickSharedAI(CurrentTime, DeltaTime);
	}

	TryCaptureNearbyPlayer();
	if (CurrentState == EEnemyState::FullChase) TickFullChase(CurrentTime);

	if (CurrentState == EEnemyState::Chase || CurrentState == EEnemyState::FullChase)
	{
		EmitChaseNoise(CurrentTime);
	}
}

ADecoyActor* AEnemyCharacter::FindBestActiveDecoy() const
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;
	ADecoyActor* Best = nullptr;
	float BestDistanceSquared = TNumericLimits<float>::Max();
	for (TActorIterator<ADecoyActor> It(World); It; ++It)
	{
		ADecoyActor* Decoy = *It;
		if (!IsValid(Decoy) || !Decoy->CanBeHeardFrom(GetActorLocation())) continue;
		const float DistanceSquared = FVector::DistSquared(GetActorLocation(), Decoy->GetActorLocation());
		if (DistanceSquared < BestDistanceSquared)
		{
			Best = Decoy;
			BestDistanceSquared = DistanceSquared;
		}
	}
	return Best;
}

bool AEnemyCharacter::FollowDecoy(float CurrentTime)
{
	ADecoyActor* Decoy = FindBestActiveDecoy();
	if (!Decoy)
	{
		if (bFollowingDecoy)
		{
			bFollowingDecoy = false;
			CurrentDecoy.Reset();
			CurrentNoise.Reset();
			if (CurrentState == EEnemyState::Chase) EnterPatrol();
		}
		return false;
	}

	const bool bNewDecoy = CurrentDecoy.Get() != Decoy;
	bFollowingDecoy = true;
	CurrentDecoy = Decoy;
	CurrentTarget.Reset();
	CurrentNoise = Decoy;
	LastKnownLocation = Decoy->GetActorLocation();
	LastStimulusTime = CurrentTime;
	bHasPatrolTarget = false;
	bWaitingAtPatrolPoint = false;
	SetSharedState(EEnemyPatrolChaseState::Chase);
	GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed;
	if (FVector::DistSquared(GetActorLocation(), LastKnownLocation) <= FMath::Square(250.0f))
	{
		if (AAIController* AIController = Cast<AAIController>(GetController())) AIController->StopMovement();
	}
	else
	{
		RequestMove(LastKnownLocation, CurrentTime, bNewDecoy);
	}
	return true;
}

void AEnemyCharacter::NotifyGemCollected()
{
	if (!HasAuthority() || !GetWorld()) return;
	if (AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		GameState->Tags.AddUnique(GemCollectedTag);
	}
	for (TActorIterator<AEnemyCharacter> It(GetWorld()); It; ++It)
	{
		It->bAnyGemCollected = true;
	}
}

void AEnemyCharacter::RegisterGemActor(AActor* Actor)
{
	if (!IsValid(Actor) || !GemPickupClass || !Actor->IsA(GemPickupClass)) return;
	Actor->OnActorBeginOverlap.AddUniqueDynamic(this, &AEnemyCharacter::OnGemOverlap);
	ObservedGems.Add(Actor);
}

void AEnemyCharacter::OnActorSpawned(AActor* Actor)
{
	RegisterGemActor(Actor);
}

void AEnemyCharacter::OnGemOverlap(AActor* GemActor, AActor* OtherActor)
{
	if (!HasAuthority() || !IsValid(GemActor)) return;
	APawn* Candidate = Cast<APawn>(OtherActor);
	if (!Candidate) return;
	TArray<APawn*> Players;
	GatherPlayers(Players);
	if (Players.Contains(Candidate)) NotifyGemCollected();
}

void AEnemyCharacter::OnCageEndOverlap(AActor*, AActor* OtherActor)
{
	APawn* Player = Cast<APawn>(OtherActor);
	if (HasAuthority() && IsValid(Player) && Player->ActorHasTag(EnemyCharacterCapturedTag))
	{
		ReleaseCapturedPlayer(Player);
	}
}

void AEnemyCharacter::UpdateGemCollection()
{
	if (bAnyGemCollected || !GetWorld()) return;
	if (const AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		if (GameState->ActorHasTag(GemCollectedTag))
		{
			bAnyGemCollected = true;
			return;
		}
	}

	TArray<APawn*> Players;
	GatherPlayers(Players);
	for (const APawn* Player : Players)
	{
		const APlayerState* GemPlayerState = Player ? Player->GetPlayerState() : nullptr;
		const FIntProperty* GemProperty = GemPlayerState
			? FindFProperty<FIntProperty>(GemPlayerState->GetClass(), GemCountProperty) : nullptr;
		if (GemProperty && GemProperty->GetPropertyValue_InContainer(GemPlayerState) > 0)
		{
			NotifyGemCollected();
			return;
		}
	}
}

void AEnemyCharacter::StartFullChase()
{
	if (!HasAuthority() || !GetWorld()) return;
	if (CurrentState == EEnemyState::Stun)
	{
		bResumeFullChaseAfterStun = true;
		return;
	}
	if (CurrentState == EEnemyState::FullChase) return;
	CurrentNoise.Reset();
	CurrentTarget.Reset();
	bHasPatrolTarget = false;
	bWaitingAtPatrolPoint = false;
	SetState(EEnemyState::FullChase);
	SetSharedState(EEnemyPatrolChaseState::Chase);
	GetCharacterMovement()->MaxWalkSpeed = ChaseSpeed;
	if (AAIController* LocalController = Cast<AAIController>(GetController())) LocalController->StopMovement();
	NextFlankSwitchTime = 0.0f;
	TickFullChase(GetWorld()->GetTimeSeconds());
}

void AEnemyCharacter::TickFullChase(float CurrentTime)
{
	APawn* Player = FindNearestPlayer();
	if (!Player)
	{
		CurrentTarget.Reset();
		if (AAIController* LocalController = Cast<AAIController>(GetController())) LocalController->StopMovement();
		return;
	}
	const bool bNewTarget = CurrentTarget.Get() != Player;
	CurrentTarget = Player;
	const FVector TargetLocation = Player->GetActorLocation();
	FVector Destination = TargetLocation;

	// When a wall blocks the direct view, alternate reachable side approaches.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MainEnemyFlank), false, this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), Player->GetPawnViewLocation(),
		ECC_Visibility, Params) && Hit.GetActor() != Player)
	{
		if (CurrentTime >= NextFlankSwitchTime)
		{
			bFlankLeft = !bFlankLeft;
			NextFlankSwitchTime = CurrentTime + 3.0f;
		}
		const FVector Direction = (TargetLocation - GetActorLocation()).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Direction)
			* (bFlankLeft ? -1.0f : 1.0f);
		const FVector Candidate = TargetLocation - Direction * FlankBehindDistance
			+ Side * FlankSideDistance;
		if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
		{
			FNavLocation FlankPoint;
			if (Navigation->ProjectPointToNavigation(Candidate, FlankPoint, FVector(300.0f)))
			{
				Destination = FlankPoint.Location;
			}
		}
	}
	RequestMove(Destination, CurrentTime, bNewTarget);
}

void AEnemyCharacter::TryCaptureNearbyPlayer()
{
	TArray<APawn*> Players;
	GatherPlayers(Players);
	APawn* Nearest = nullptr;
	float BestDistanceSquared = FMath::Square(CaptureDistance);
	for (APawn* Player : Players)
	{
		if (!IsAvailablePlayer(Player)) continue;
		const float DistanceSquared = FVector::DistSquared(GetActorLocation(), Player->GetActorLocation());
		if (DistanceSquared <= BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			Nearest = Player;
		}
	}
	if (Nearest) CapturePlayer(Nearest);
}

void AEnemyCharacter::CapturePlayer(APawn* Player)
{
	if (!HasAuthority() || CurrentState == EEnemyState::Stun || !IsAvailablePlayer(Player)) return;

	AActor* DestinationActor = CageActor.Get();
	if (!DestinationActor)
	{
		if (UClass* CageClass = LoadClass<AActor>(nullptr,
			TEXT("/Game/FirstPerson/Blueprints/BP_Cage.BP_Cage_C")))
		{
			for (TActorIterator<AActor> It(GetWorld()); It; ++It)
			{
				if (It->IsA(CageClass))
				{
					DestinationActor = *It;
					break;
				}
			}
		}
	}
	FVector Destination = CageLocation;
	if (DestinationActor)
	{
		if (BoundCageActor.Get() != DestinationActor)
		{
			if (BoundCageActor.IsValid())
			{
				BoundCageActor->OnActorEndOverlap.RemoveDynamic(this, &AEnemyCharacter::OnCageEndOverlap);
			}
			DestinationActor->OnActorEndOverlap.AddUniqueDynamic(this, &AEnemyCharacter::OnCageEndOverlap);
			BoundCageActor = DestinationActor;
		}
		Destination = DestinationActor->GetActorLocation();
		TArray<USceneComponent*> Components;
		DestinationActor->GetComponents<USceneComponent>(Components);
		for (USceneComponent* Component : Components)
		{
			if (Component && Component->GetFName() == FName(TEXT("CagePoint")))
			{
				Destination = Component->GetComponentLocation();
				break;
			}
		}
	}
	else if (CageLocation.IsNearlyZero())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: capture needs a CageActor, BP_Cage, or CageLocation."),
			*GetName());
		return;
	}

	Player->Tags.AddUnique(EnemyCharacterCapturedTag);
	if (AAIController* LocalController = Cast<AAIController>(GetController())) LocalController->StopMovement();
	if (ACharacter* Character = Cast<ACharacter>(Player))
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
	}
	Player->SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics);
	CurrentTarget.Reset();
	CurrentNoise.Reset();
	if (CurrentState != EEnemyState::FullChase) EnterPatrol();
}

void AEnemyCharacter::ReleaseCapturedPlayer(APawn* Player)
{
	if (HasAuthority() && IsValid(Player)) Player->Tags.Remove(EnemyCharacterCapturedTag);
}

void AEnemyCharacter::ApplyEMP(float StunDuration)
{
	if (!HasAuthority() || !GetWorld() || !FMath::IsFinite(StunDuration)) return;
	const float EffectiveDuration = FMath::Max(5.0f, StunDuration);
	if (CurrentState != EEnemyState::Stun)
	{
		bResumeFullChaseAfterStun = CurrentState == EEnemyState::FullChase;
	}
	CurrentTarget.Reset();
	CurrentNoise.Reset();
	bHasPatrolTarget = false;
	bWaitingAtPatrolPoint = false;
	if (AAIController* LocalController = Cast<AAIController>(GetController())) LocalController->StopMovement();
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetState(EEnemyState::Stun);
	GetWorldTimerManager().SetTimer(StunTimerHandle, this, &AEnemyCharacter::EndStun,
		EffectiveDuration, false);
}

void AEnemyCharacter::EndStun()
{
	if (!HasAuthority()) return;
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (bResumeFullChaseAfterStun
		|| (!bAnyGemCollected && GetWorld()->GetTimeSeconds() >= NoGemFullChaseDelaySeconds))
	{
		bResumeFullChaseAfterStun = false;
		StartFullChase();
	}
	else
	{
		EnterPatrol();
	}
}

void AEnemyCharacter::EmitChaseNoise(float CurrentTime)
{
	if (CurrentTime < NextNoiseTime) return;
	NextNoiseTime = CurrentTime + FMath::Max(EmittedNoiseInterval, 0.05f);
	if (EmittedNoiseRadius <= 0.0f || EmittedNoiseDuration <= 0.0f) return;

	const FTransform SpawnTransform(GetActorRotation(), GetActorLocation());
	ANoiseActor* Pulse = GetWorld()->SpawnActorDeferred<ANoiseActor>(
		ANoiseActor::StaticClass(), SpawnTransform, this, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Pulse) return;
	Pulse->Radius = EmittedNoiseRadius;
	Pulse->Duration = EmittedNoiseDuration;
	Pulse->bFromMainEnemy = true;
	Pulse->bDrawDebug = false;
	Pulse->FinishSpawning(SpawnTransform);
}

void AEnemyCharacter::OnOverlapBegin(UPrimitiveComponent*, AActor* OtherActor,
	UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	APawn* Player = Cast<APawn>(OtherActor);
	if (!HasAuthority() || CurrentState == EEnemyState::Stun || !IsAvailablePlayer(Player)) return;
	TArray<APawn*> Players;
	GatherPlayers(Players);
	if (Players.Contains(Player)
		&& FVector::DistSquared(GetActorLocation(), Player->GetActorLocation())
			<= FMath::Square(CaptureDistance))
	{
		CapturePlayer(Player);
	}
}

AEnemyCharacter* AEnemyCharacter::SpawnAdditionalMainEnemy(
	UObject* WorldContextObject, TSubclassOf<AEnemyCharacter> EnemyClass,
	const FTransform& SpawnTransform)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_Client) return nullptr;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* SpawnClass = EnemyClass.Get();
	if (!SpawnClass)
	{
		SpawnClass = LoadClass<AEnemyCharacter>(nullptr,
			TEXT("/Game/Koguchi/BP_EnemyCharacter.BP_EnemyCharacter_C"));
	}
	if (!SpawnClass) SpawnClass = StaticClass();
	return World->SpawnActor<AEnemyCharacter>(SpawnClass, SpawnTransform, Params);
}
