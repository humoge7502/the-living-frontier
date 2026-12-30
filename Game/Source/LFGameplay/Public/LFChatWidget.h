#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/EditableTextBox.h"
#include "LFChatRelay.h"
#include "LFChatWidget.generated.h"

class UTextBlock;
class UEditableTextBox;
class UBorder;

/**
 * In-game chat panel (all-C++ UMG, same construction pattern as the trade panel).
 *
 * Opened with the Chat action (Enter). While open it takes keyboard focus so typing goes to the
 * box rather than to the character; Enter submits, Escape closes.
 *
 * It performs no validation of its own: the text goes to the local pawn's Say(), which either
 * applies it directly (listen-server host) or sends ServerSay. Every decision about what is
 * accepted - length, emptiness, rate - belongs to the server-side relay, so a modified client that
 * skipped this panel entirely would still get the same answers.
 */
UCLASS()
class LFGAMEPLAY_API ULFChatWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** True while the input box has focus and typing should not reach the character. */
	bool IsChatOpen() const { return bChatOpen; }

	void OpenChat();
	void CloseChat();

	/** Submits the current box contents and clears it. Empty submissions are ignored locally too. */
	void SubmitCurrentText();

	/** Speakers muted locally on this client (lowercased keys). Exposed for the automation tests. */
	const TSet<FString>& GetMutedSpeakers() const { return MutedSpeakers; }

	/**
	 * Handles a typed line that is a local chat command. Returns true when the line was consumed
	 * locally and must NOT be sent to the server; OutNotice receives the feedback text to show.
	 * Commands: /who (lists the players in this session when OnlineNames is supplied), /mute <name>,
	 * /unmute <name>, /muted, /help. Any other "/..." line is an unknown command and is consumed
	 * locally too. Names are matched case-insensitively (stored lowercased). FRONTIER (world
	 * announcements) can never be muted. Static/pure so automation tests can exercise it without
	 * constructing a widget.
	 */
	static bool ApplyLocalCommand(const FString& Typed, TSet<FString>& InOutMutedSpeakers, FString& OutNotice,
		const TArray<FString>* OnlineNames = nullptr);

	/** "Online (N): A, B" from the supplied names (trimmed, unique, sorted); "No players online." when empty. */
	static FString FormatWhoLine(const TArray<FString>& Names);

	/**
	 * Parses a private-message command (/tell, /whisper or /w). Returns true when the line is one
	 * of those commands and must be routed privately. On valid input OutTarget and OutMessage are
	 * set and OutError is empty; malformed input leaves both empty and sets OutError to usage.
	 * Quoted recipient names may contain spaces. Pure/static for the automation tests.
	 */
	static bool ParseTellCommand(const FString& Typed, FString& OutTarget, FString& OutMessage, FString& OutError);

	/**
	 * Parses /reply <message> or /r <message> against the last private counterparty. Returns true
	 * when the line is a reply command and must be routed privately. A missing last target or an
	 * empty message sets OutError and leaves the outputs empty.
	 */
	static bool ParseReplyCommand(const FString& Typed, const FString& LastTarget, FString& OutTarget, FString& OutMessage, FString& OutError);

	/** " [PM] you -> Name: text" (outgoing) or " [PM] Name -> you: text" (incoming). */
	static FString FormatPrivateLine(const FString& OtherName, const FString& Text, bool bOutgoing);

	/**
	 * Adds one delivered private line to the local transcript and refreshes it. Returns false
	 * when an incoming line was hidden by the local mute list (so no toast should be shown).
	 */
	bool ReceivePrivateMessage(const FString& OtherName, const FString& Text, bool bOutgoing);

	/** Shows a server-side private-message failure/usage notice locally. */
	void ReceivePrivateNotice(const FString& Notice);

	/** True when the local private transcript contains Fragment (probe/diagnostics only). */
	bool HasPrivateLineContaining(const FString& Fragment) const;

	/**
	 * Builds the transcript text from the relay's lines, hiding lines whose speaker is muted.
	 * FRONTIER announcements are never hidden. Static/pure so automation tests can exercise it.
	 */
	static FString BuildTranscript(const TArray<FLFChatLine>& Lines, const TSet<FString>& InMutedSpeakers);

	/**
	 * Serialises the mute set for storage in GameUserSettings.ini: sorted, newline-separated,
	 * lower-cased names (blank entries and FRONTIER are dropped; names are capped at 40 chars,
	 * the same limit the chat relay applies to a speaker).
	 */
	static FString SerializeMutedSpeakers(const TSet<FString>& InMutedSpeakers);

	/** Parses a stored mute list into OutMutedSpeakers (lower-cased, trimmed, blanks/FRONTIER skipped). */
	static void ParseMutedSpeakers(const FString& Stored, TSet<FString>& OutMutedSpeakers);

private:
	/** Bound to the input box: Enter submits the line, any other commit just drops the text. */
	UFUNCTION()
	void OnTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> TranscriptText;
	UPROPERTY() TObjectPtr<UTextBlock> HintText;
	UPROPERTY() TObjectPtr<UEditableTextBox> InputBox;

	bool bChatOpen = false;

	/** Speakers this client has muted. Loaded from / saved to [LFChat] MutedSpeakers; never sent to the server. */
	TSet<FString> MutedSpeakers;

	/** Feedback for the last local command, shown at the top of the transcript until the next one. */
	FString LocalNotice;

	/** Private lines shown in this client's transcript; never part of the replicated public relay. */
	TArray<FString> PrivateLines;

	/** Last player who sent us a PM or received one from us; /reply addresses them. */
	FString LastPrivateTarget;

	/** How many private lines one client keeps in its session transcript. */
	static constexpr int32 MaxPrivateLines = 12;

	/** Relay revision last rendered, so the transcript only rebuilds when a line arrives. */
	int32 RevisionSeen = -1;

	/** Rebuilds the transcript text from the relay's replicated lines. */
	void RefreshTranscript();

	/** Routes one private line through the local pawn's Whisper verb. */
	void SendPrivateMessage(const FString& Target, const FString& Message);

	/** Loads the persisted mute list from [LFChat] MutedSpeakers (GameUserSettings.ini). */
	void LoadMutedSpeakersFromConfig();

	/** Persists the mute list to [LFChat] MutedSpeakers (GameUserSettings.ini). */
	void SaveMutedSpeakersToConfig() const;
};
