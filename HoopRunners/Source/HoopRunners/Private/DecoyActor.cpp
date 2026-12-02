#include "DecoyActor.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Perception/AISense_Hearing.h"
#include "UObject/ConstructorHelpers.h"

ADecoyActor::ADecoyActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetCanBeDamaged(false);
	SetReplicateMovement(false); // The root never moves after placement.
	Tags.Add(FName(TEXT("Decoy")));
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(SceneRoot);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetRelativeScale3D(FVector(0.35f));
	VisualMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 18.0f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded()) VisualMesh->SetStaticMesh(SphereMesh.Object);
}

void ADecoyActor::BeginPlay()
{
	Super::BeginPlay();
	BaseVisualLocation = VisualMesh->GetRelativeLocation();
	if (HasAuthority())
	{
		ExpirationTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.1f, LifetimeSeconds);
		SetLifeSpan(LifetimeSeconds);
	}
}

void ADecoyActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!VisualMesh || !GetWorld()) return;
	// Emit a Decoy-tagged hearing stimulus on every server frame while alive.
	if (HasAuthority() && IsActive())
	{
		UAISense_Hearing::ReportNoiseEvent(GetWorld(), GetActorLocation(), 1.0f,
			this, NoiseRadius, FName(TEXT("Decoy")));
	}
	const float Phase = GetWorld()->GetTimeSeconds() * BouncesPerSecond * 2.0f * PI;
	const float Height = FMath::Abs(FMath::Sin(Phase)) * BounceHeight;
	VisualMesh->SetRelativeLocation(BaseVisualLocation + FVector(
		FMath::Sin(Phase * 0.5f) * 14.0f,
		FMath::Cos(Phase * 0.5f) * 14.0f, Height));
}

bool ADecoyActor::IsActive() const
{
	return IsValid(this) && !IsActorBeingDestroyed() && GetWorld()
		&& (!HasAuthority() || GetWorld()->GetTimeSeconds() < ExpirationTime);
}

bool ADecoyActor::CanBeHeardFrom(const FVector& ListenerLocation) const
{
	return IsActive() && FVector::DistSquared(GetActorLocation(), ListenerLocation)
		<= FMath::Square(NoiseRadius);
}
