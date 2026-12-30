#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LFGuildWidget.generated.h"

class UBorder;
class UButton;
class UEditableTextBox;
class UTextBlock;
class ALivingFrontierCharacter;

/**
 * Frontier Guilds panel (all-C++ UMG, opened with G).
 *
 * The guild records live on the Nakama backend (lf_guild_create / info / list / my / join /
 * leave / kick, T-197B). This panel is a thin client: every request is sent through the local
 * player controller's ServerBackendRpc (the SERVER's per-player Nakama session is the only
 * authenticated one - the client copy of the persistence component is disabled by design) and
 * the panel renders only what the backend answers. Nothing here is authoritative: the backend
 * re-validates names, tags, ownership, the 16-member cap and that only the leader kicks.
 */
UCLASS()
class LFGAMEPLAY_API ULFGuildWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	bool IsPanelOpen() const { return bPanelOpen; }
	void SetPanelOpen(bool bOpen);

	/** Trims, collapses whitespace, strips control chars, caps at 32; empty string when invalid. */
	static FString SanitizeGuildName(const FString& Raw);

	/** Trims + upper-cases; empty unless 2-5 ASCII letters/digits. */
	static FString NormalizeGuildTag(const FString& Raw);

	/** "gld_<TAG>_<12 hex>" - matches the backend's [A-Za-z0-9_-]{1,40} id rule. */
	static FString MakeGuildId(const FString& Tag, const FString& GuidDigits);

	/** lf_guild_list JSON -> summary line ("3 guild(s) on record:"), tag->guildId map and rows. */
	static FString ParseDirectory(const FString& Json, TMap<FString, FString>& OutTagToId, TArray<FString>& OutLines);

	/** lf_guild_my JSON -> display text; OutGuildId/OutTag are set only when in a guild. */
	static FString ParseMyGuild(const FString& Json, FString& OutGuildId, FString& OutTag);

	/** true when the reply has ok:true; otherwise OutMessage carries "error: message". */
	static bool ParseGuildReply(const FString& Json, bool bTransportOk, FString& OutMessage);

	/** true when the reply JSON carries "field": true. */
	static bool GuildReplyFlag(const FString& Json, const TCHAR* Field);

	/** String field of a reply JSON ("" when absent). */
	static FString GuildReplyString(const FString& Json, const TCHAR* Field);

	/** JSON payload builders (proper JSON serialisation, so quotes cannot break out). */
	static FString BuildCreatePayload(const FString& GuildId, const FString& Name, const FString& Tag, const FString& CharacterId);
	static FString BuildJoinPayload(const FString& GuildId, const FString& CharacterId);
	static FString BuildLeavePayload(const FString& GuildId);

	/** One guild member from the lf_guild_my / lf_guild_info sheet (userId is the kick target). */
	struct FMember
	{
		FString UserId;
		FString Name;
		FString Role;
	};

	/** lf_guild_my JSON -> flat member list (same order as the numbered rows ParseMyGuild prints). */
	static void ParseMyGuildMembers(const FString& Json, TArray<FMember>& OutMembers);

	/** Parses the 1-based member number typed in the kick field; -1 unless a number in [1, Count]. */
	static int32 ParseMemberNumber(const FString& Raw, int32 Count);

	/** JSON payload for lf_guild_kick (leader only; the backend re-validates everything). */
	static FString BuildKickPayload(const FString& GuildId, const FString& TargetUserId);

	/** Test hook (client probe): fills the form fields and runs the matching button handler. */
	void ProbeRunAction(const FString& Action, const FString& Arg1, const FString& Arg2);

	/** Test hook: the current status line / MY GUILD block text. */
	FString ProbeGetStatus() const;
	FString ProbeGetMyGuildText() const;

	/**
	 * Test hook (headless probe): UMG widgets do not tick under -nullrhi, so the probe pumps the
	 * backend reply inbox itself; in a rendered session NativeTick does this every frame.
	 */
	void ProbePumpReplies();

private:
	UFUNCTION() void OnCreateClicked();
	UFUNCTION() void OnJoinClicked();
	UFUNCTION() void OnLeaveClicked();
	UFUNCTION() void OnKickClicked();
	UFUNCTION() void OnRefreshClicked();
	UFUNCTION() void OnCloseClicked();

	void RefreshAll();
	void SendGuildRpc(const FString& RpcId, const FString& Payload, const FString& Kind);
	void DispatchReplies();
	void HandleReply(const FString& Kind, bool bTransportOk, const FString& Json);
	void SetStatus(const FString& Text);
	FString GetLocalCharacterId() const;

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UTextBlock> MyGuildText;
	UPROPERTY() TObjectPtr<UTextBlock> DirectoryText;
	UPROPERTY() TObjectPtr<UEditableTextBox> NameInput;
	UPROPERTY() TObjectPtr<UEditableTextBox> TagInput;
	UPROPERTY() TObjectPtr<UEditableTextBox> JoinTagInput;
	UPROPERTY() TObjectPtr<UEditableTextBox> KickIndexInput;

	/** tag (upper-case) -> guildId, from the last lf_guild_list reply. */
	TMap<FString, FString> TagToGuildId;
	/** Request id -> what the reply is for ("list", "my", "create", "join", "leave"). */
	TMap<int32, FString> PendingKinds;
	FString MyGuildId;
	FString MyGuildTag;
	TArray<FMember> MyMembers;
	/** Name of the member the in-flight kick targets (for the result line). */
	FString PendingKickName;
	int32 NextRequestId = 0;
	double LastRefreshTime = -1000.0;
	bool bPanelOpen = false;
	bool bMutationInFlight = false;
};
