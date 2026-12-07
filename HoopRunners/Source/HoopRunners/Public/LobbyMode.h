
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "LobbyMode.generated.h"

UCLASS()
class HOOPRUNNERS_API ALobbyMode : public AGameMode
{
    GENERATED_BODY()

public:
    ALobbyMode();

    // 接続前の参加条件を確認
    virtual void PreLogin(
        const FString& Options,
        const FString& Address,
        const FUniqueNetIdRepl& UniqueId,
        FString& ErrorMessage
    ) override;

    // プレイヤー参加時
    virtual void PostLogin(APlayerController* NewPlayer) override;

    // ゲーム開始
    UFUNCTION(BlueprintCallable, Category = "Lobby")
    void StartGame();

    // 現在の参加人数を取得
    UFUNCTION(BlueprintPure, Category = "Lobby")
    int32 GetCurrentPlayerCount();

    // ゲームオーバー通知
    UFUNCTION(BlueprintCallable, Category = "Game")
    void NotifyGameOver();

    // ゲームクリア通知
    UFUNCTION(BlueprintCallable, Category = "Game")
    void NotifyGameClear();

    // 最低参加人数
    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    int32 MinPlayers = 1;

    // 最大参加人数
    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    int32 MaxPlayers = 4;

    // ゲームマップ
    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    FString GameMapName = TEXT("/Game/FirstPerson/Lvl_Hoshino");

    // ゲーム開始処理中か
    UPROPERTY()
    bool bIsStartingGame = false;

private:
    // プレイヤー退出時
    virtual void Logout(AController* Exiting) override;

    // 全プレイヤーに参加人数を通知
    void UpdatePlayerCount();

    // 現在の参加人数
    int32 CurrentPlayerCount = 0;
};
