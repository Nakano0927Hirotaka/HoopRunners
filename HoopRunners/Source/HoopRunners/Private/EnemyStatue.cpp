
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
    bAutoRunSharedAI = false;
}

// --------------------------------------------------
// BeginPlay
// --------------------------------------------------
void AEnemyStatue::BeginPlay()
{
    // 画面に実行確認を表示
    if (GEngine)
    {
        GEngine->AddOnScreenDebugMessage(
            -1,
            10.0f,
            FColor::Red,
            TEXT("EnemyStatue BeginPlay START")
        );
    }

    UE_LOG(LogTemp, Error,
        TEXT("EnemyStatue BeginPlay START"));

    Super::BeginPlay();

    UE_LOG(LogTemp, Error,
        TEXT("EnemyStatue BeginPlay AFTER SUPER"));

    if (!HasAuthority()) return;

    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    GetCharacterMovement()->MaxWalkSpeed = BooMoveSpeed;

    AAIController* AI = Cast<AAIController>(GetController());

    if (AI)
    {
        AI->StopMovement();

        UE_LOG(LogTemp, Error,
            TEXT("EnemyStatue AIController OK"));
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("EnemyStatue AIController NULL"));
    }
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

    if (!AI)
    {
        UE_LOG(LogTemp, Error, TEXT("Statue: AIController NULL"));
        return;
    }

    // 見られている場合は移動停止
    if (bIsWatched)
    {
        UE_LOG(LogTemp, Warning, TEXT("Statue: WATCHED - STOP"));
        AI->StopMovement();
        return;
    }

    // 見られていない場合
    UE_LOG(LogTemp, Warning, TEXT("Statue: NOT WATCHED - MOVE"));

    // 最も近いプレイヤーを取得
    APawn* Target = FindNearestBooTarget();

    if (!Target)
    {
        AI->StopMovement();
        return;
    }

    // 移動速度を設定
    GetCharacterMovement()->MaxWalkSpeed = BooMoveSpeed;

    // 一定間隔で移動先を更新
    const float CurrentTime = GetWorld()->GetTimeSeconds();

    if (CurrentTime >= NextBooMoveTime)
    {
        NextBooMoveTime = CurrentTime + MoveInterval;

        // プレイヤーに向かって移動
        const EPathFollowingRequestResult::Type Result =
            AI->MoveToActor(Target, StopDistance);

        // 移動命令の結果を確認
        FString ResultText;

        switch (Result)
        {
        case EPathFollowingRequestResult::Failed:
            ResultText = TEXT("Failed");
            break;

        case EPathFollowingRequestResult::AlreadyAtGoal:
            ResultText = TEXT("AlreadyAtGoal");
            break;

        case EPathFollowingRequestResult::RequestSuccessful:
            ResultText = TEXT("RequestSuccessful");
            break;

        default:
            ResultText = TEXT("Unknown");
            break;
        }

        UE_LOG(LogTemp, Warning,
            TEXT("Statue: Move Result=%s Target=%s"),
            *ResultText,
            *Target->GetName());
    }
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
