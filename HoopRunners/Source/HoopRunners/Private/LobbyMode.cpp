#include "LobbyMode.h"
#include "MyPlayerController.h"
#include "GameFramework/PlayerController.h"

ALobbyMode::ALobbyMode()
{
    // 使用するPlayerController
    PlayerControllerClass = AMyPlayerController::StaticClass();

    // RoomMapではプレイヤーキャラクターを生成しない
    DefaultPawnClass = nullptr;
}

// --------------------------------------------------
// 接続前の参加条件チェック
// --------------------------------------------------
void ALobbyMode::PreLogin(
    const FString& Options,
    const FString& Address,
    const FUniqueNetIdRepl& UniqueId,
    FString& ErrorMessage)
{
    // UE標準の接続チェック
    Super::PreLogin(Options, Address, UniqueId, ErrorMessage);

    // 標準チェックに失敗した場合は終了
    if (!ErrorMessage.IsEmpty())
    {
        return;
    }

    // ゲーム開始後は新規参加・再接続を禁止
    if (bIsStartingGame)
    {
        ErrorMessage = TEXT("Game already started.");
        UE_LOG(LogTemp, Warning, TEXT("PreLogin: Game already started."));
        return;
    }

    // 現在の参加人数を取得
    const int32 PlayerCount = GetNumPlayers();

    // 最大人数に達している場合は接続拒否
    if (PlayerCount >= MaxPlayers)
    {
        ErrorMessage = TEXT("Room is full.");
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("PreLogin: Room is full. Current=%d Max=%d"),
            GetNumPlayers(),
            MaxPlayers
        );
        return;
    }
}


// --------------------------------------------------
// プレイヤー参加時
// --------------------------------------------------
void ALobbyMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

    // 現在の参加人数を取得
    CurrentPlayerCount = GetNumPlayers();

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("PostLogin: CurrentPlayerCount = %d"),
        CurrentPlayerCount
    );

    // 全プレイヤーに人数を通知
    UpdatePlayerCount();
}

// --------------------------------------------------
// プレイヤー退出時
// --------------------------------------------------
void ALobbyMode::Logout(AController* Exiting)
{
    Super::Logout(Exiting);

    // 退出後の実際の参加人数を取得
    CurrentPlayerCount = GetNumPlayers();

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("Logout: CurrentPlayerCount = %d"),
        CurrentPlayerCount
    );

    // 残っているプレイヤーに人数を通知
    UpdatePlayerCount();
}

// --------------------------------------------------
// 全プレイヤーに参加人数を通知
// --------------------------------------------------
void ALobbyMode::UpdatePlayerCount()
{
    // 現在の参加人数を更新
    CurrentPlayerCount = GetNumPlayers();

    // 接続中の全プレイヤーに通知
    for (FConstPlayerControllerIterator It =
        GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        AMyPlayerController* PC =
            Cast<AMyPlayerController>(It->Get());

        if (PC)
        {
            UE_LOG(
                LogTemp,
                Warning,
                TEXT("Sending player count to %s: %d/%d"),
                *PC->GetName(),
                CurrentPlayerCount,
                MaxPlayers
            );

            PC->UpdatePlayers(CurrentPlayerCount, MaxPlayers);
        }
    }
}

// --------------------------------------------------
// ゲーム開始
// --------------------------------------------------
void ALobbyMode::StartGame()
{
    // サーバー以外からの実行を禁止
    if (!HasAuthority())
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("StartGame: No Authority")
        );
        return;
    }

    // すでに開始処理中なら終了
    if (bIsStartingGame)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("StartGame: Already starting")
        );
        return;
    }

    UWorld* World = GetWorld();

    // Worldの存在確認
    if (!World)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("StartGame: World is NULL")
        );
        return;
    }

    // 現在の参加人数を取得
    CurrentPlayerCount = GetNumPlayers();

    // 最低人数に達していない場合は開始しない
    if (CurrentPlayerCount < MinPlayers)
    {
        UE_LOG(
            LogTemp,
            Warning,
            TEXT("StartGame: Not enough players! Current=%d Min=%d"),
            CurrentPlayerCount,
            MinPlayers
        );
        return;
    }

    // 最大人数を超えている場合は開始しない
    if (CurrentPlayerCount > MaxPlayers)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("StartGame: Too many players! Current=%d Max=%d"),
            CurrentPlayerCount,
            MaxPlayers
        );
        return;
    }

    // マップ名確認
    if (GameMapName.IsEmpty())
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("StartGame: GameMapName is empty")
        );
        return;
    }

    // 参加人数をログに表示
    UE_LOG(
        LogTemp,
        Warning,
        TEXT("StartGame: Starting with %d players."),
        CurrentPlayerCount
    );

    // ここで新規参加を禁止
    bIsStartingGame = true;

    // ゲームマップへ移動
    const bool bTravelStarted =
        World->ServerTravel(GameMapName, true);

    UE_LOG(
        LogTemp,
        Warning,
        TEXT("StartGame: ServerTravel returned %d"),
        bTravelStarted
    );

    // 遷移開始に失敗した場合は再試行可能にする
    if (!bTravelStarted)
    {
        bIsStartingGame = false;
    }
}

// --------------------------------------------------
// 現在の参加人数を取得
// --------------------------------------------------
int32 ALobbyMode::GetCurrentPlayerCount()
{
    return GetNumPlayers();
}

// --------------------------------------------------
// ゲームオーバー通知
// --------------------------------------------------
void ALobbyMode::NotifyGameOver()
{
    if (!HasAuthority())
    {
        return;
    }

    // 全プレイヤーにゲームオーバーを通知
    for (FConstPlayerControllerIterator It =
        GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        AMyPlayerController* PC =
            Cast<AMyPlayerController>(It->Get());

        if (PC)
        {
            PC->ShowGameOver();
        }
    }
}

// --------------------------------------------------
// ゲームクリア通知
// --------------------------------------------------
void ALobbyMode::NotifyGameClear()
{
    if (!HasAuthority())
    {
        return;
    }

    // 全プレイヤーにゲームクリアを通知
    for (FConstPlayerControllerIterator It =
        GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        AMyPlayerController* PC = Cast<AMyPlayerController>(It->Get());

        if (PC)
        {
            PC->ShowGameClear();
        }
    }
}
