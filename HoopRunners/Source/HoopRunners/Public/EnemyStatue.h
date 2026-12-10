
#pragma once

#include "CoreMinimal.h"
#include "EnemyBaseCharacter.h"
#include "EnemyStatue.generated.h"

UCLASS()
class HOOPRUNNERS_API AEnemyStatue : public AEnemyBaseCharacter
{
    GENERATED_BODY()

public:
    AEnemyStatue();

    virtual void Tick(float DeltaTime) override;

protected:
    virtual void BeginPlay() override;

    // プレイヤーに見られているか確認
    bool IsWatchedByAnyPlayer() const;

    // 最も近いプレイヤーを取得
    APawn* FindNearestBooTarget() const;

    // 銅像専用の巡回処理
    virtual void TickPatrol(float CurrentTime, float DeltaTime) override;

    // 移動速度
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Statue")
    float BooMoveSpeed = 350.0f;

    // 停止する距離
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Statue")
    float StopDistance = 150.0f;

    // 視線判定の最大距離
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Statue")
    float WatchRange = 6000.0f;

    // 視線判定の角度
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Statue")
    float WatchAngle = 35.0f;

    // 移動指示の更新間隔
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Statue")
    float MoveInterval = 0.35f;

private:
    // 次回の移動指示時刻
    float NextBooMoveTime = 0.0f;

    // 現在見られているか
    bool bIsWatched = false;
};
