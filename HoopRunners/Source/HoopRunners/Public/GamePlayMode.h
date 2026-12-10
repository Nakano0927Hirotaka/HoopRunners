#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GamePlayMode.generated.h"

UCLASS()
class HOOPRUNNERS_API AGamePlayMode : public AGameModeBase
{
    GENERATED_BODY()

public:

    // 接続前の参加条件チェック
    virtual void PreLogin(
        const FString& Options,
        const FString& Address,
        const FUniqueNetIdRepl& UniqueId,
        FString& ErrorMessage
    ) override;
};