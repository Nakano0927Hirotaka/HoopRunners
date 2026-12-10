#include "GamePlayMode.h"

// --------------------------------------------------
// ゲーム中の新規参加・再接続を禁止
// --------------------------------------------------
void AGamePlayMode::PreLogin(
    const FString& Options,
    const FString& Address,
    const FUniqueNetIdRepl& UniqueId,
    FString& ErrorMessage)
{
    // UE標準の接続チェック
    Super::PreLogin(
        Options,
        Address,
        UniqueId,
        ErrorMessage
    );

    // 標準チェックに失敗した場合は終了
    if (!ErrorMessage.IsEmpty())
    {
        return;
    }

    // ゲーム中の接続を拒否
    ErrorMessage = TEXT("Game already started.");

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("PreLogin: Game is already running. Connection rejected.")
    );
}