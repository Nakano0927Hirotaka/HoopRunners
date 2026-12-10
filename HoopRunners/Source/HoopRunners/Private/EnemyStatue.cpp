
#include "EnemyStatue.h"

#include "AIController.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "Engine/World.h"

// --------------------------------------------------
// コンストラクタ
// --------------------------------------------------
AEnemyStatue::AEnemyStatue()
{
    // 共通の巡回・追跡AIを停止
    bAutoRunSharedAI = true;
}

// --------------------------------------------------
// BeginPlay
// --------------------------------------------------
void AEnemyStatue::BeginPlay()
{
    Super::BeginPlay();

    if (!HasAuthority()) return;

    // 銅像の移動速度
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    GetCharacterMovement()->MaxWalkSpeed = PatrolSpeed;
}

// --------------------------------------------------
// Tick
// --------------------------------------------------
void AEnemyStatue::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // サーバー側だけでAIを動作させる
    if (!HasAuthority() || !GetWorld()) return;

    // プレイヤーに見られているか確認
    bIsWatched = IsWatchedByAnyPlayer();

    AAIController* AI = Cast<AAIController>(GetController());

    if (!AI) return;

    // プレイヤーに見られている場合
    if (bIsWatched)
    {
        // 移動を停止
        AI->StopMovement();

        // 巡回地点を一度リセット
        bHasPatrolTarget = false;
        bWaitingAtPatrolPoint = false;

        return;
    }
    TickSharedAI(GetWorld()->GetTimeSeconds(), DeltaTime);
}


// --------------------------------------------------
// プレイヤーに見られているか確認
// --------------------------------------------------
bool AEnemyStatue::IsWatchedByAnyPlayer() const
{
    UWorld* World = GetWorld();

    if (!World) return false;

    // 敵の確認位置
    const FVector EnemyLocation =
        GetActorLocation() + FVector(0.0f, 0.0f, 80.0f);

    // 全プレイヤーを確認
    for (FConstPlayerControllerIterator It =
        World->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();

        if (!PC || !PC->GetPawn()) continue;

        // プレイヤーのカメラ位置と向きを取得
        FVector ViewLocation;
        FRotator ViewRotation;

        PC->GetPlayerViewPoint(ViewLocation, ViewRotation);

        // 敵までの方向
        const FVector ToEnemy =
            EnemyLocation - ViewLocation;

        const float Distance = ToEnemy.Size();

        // 視界範囲外なら次のプレイヤーへ
        if (Distance > WatchRange || Distance <= 0.0f)
        {
            continue;
        }

        // 視線の角度を確認
        const float Dot =
            FVector::DotProduct(
                ViewRotation.Vector(),
                ToEnemy.GetSafeNormal()
            );

        const float MinDot =
            FMath::Cos(FMath::DegreesToRadians(WatchAngle));

        // 視界の外なら次のプレイヤーへ
        if (Dot < MinDot)
        {
            continue;
        }

        // 敵との間に壁があるか確認
        FCollisionQueryParams Params(
            SCENE_QUERY_STAT(BooWatchCheck),
            false,
            this
        );

        Params.AddIgnoredActor(PC->GetPawn());

        FHitResult Hit;

        const bool bHit = World->LineTraceSingleByChannel(
            Hit,
            ViewLocation,
            EnemyLocation,
            ECC_Visibility,
            Params
        );

        // 遮蔽物がなく敵が見えている場合
        if (!bHit || Hit.GetActor() == this)
        {
            return true;
        }
    }

    // 誰も見ていない
    return false;
}

// --------------------------------------------------
// 最も近いプレイヤーを取得
// --------------------------------------------------
APawn* AEnemyStatue::FindNearestBooTarget() const
{
    UWorld* World = GetWorld();

    if (!World) return nullptr;

    APawn* BestTarget = nullptr;

    float BestDistance =
        TNumericLimits<float>::Max();

    // 全プレイヤーから最も近い相手を探す
    for (FConstPlayerControllerIterator It =
        World->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();

        if (!PC) continue;

        APawn* Player = PC->GetPawn();

        if (!IsValid(Player)) continue;

        // 捕獲済みプレイヤーは対象外
        if (Player->ActorHasTag(TEXT("Captured")))
        {
            continue;
        }

        const float Distance =
            FVector::DistSquared(
                GetActorLocation(),
                Player->GetActorLocation()
            );

        if (Distance < BestDistance)
        {
            BestDistance = Distance;
            BestTarget = Player;
        }
    }

    return BestTarget;
}

// --------------------------------------------------
// 銅像専用の巡回処理
// --------------------------------------------------
void AEnemyStatue::TickPatrol(float CurrentTime, float DeltaTime)
{
    // 見られている間は巡回しない
    if (bIsWatched) return;

    // 親クラスの巡回処理を実行
    Super::TickPatrol(CurrentTime, DeltaTime);
}
