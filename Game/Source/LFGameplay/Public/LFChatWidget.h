#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/EditableTextBox.h"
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
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** True while the input box has focus and typing should not reach the character. */
	bool IsChatOpen() const { return bChatOpen; }

	void OpenChat();
	void CloseChat();

	/** Submits the current box contents and clears it. Empty submissions are ignored locally too. */
	void SubmitCurrentText();

private:
	/** Bound to the input box: Enter submits the line, any other commit just drops the text. */
	UFUNCTION()
	void OnTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UPROPERTY() TObjectPtr<UBorder> Panel;
	UPROPERTY() TObjectPtr<UTextBlock> TranscriptText;
	UPROPERTY() TObjectPtr<UTextBlock> HintText;
	UPROPERTY() TObjectPtr<UEditableTextBox> InputBox;

	bool bChatOpen = false;

	/** Relay revision last rendered, so the transcript only rebuilds when a line arrives. */
	int32 RevisionSeen = -1;

	/** Rebuilds the transcript text from the relay's replicated lines. */
	void RefreshTranscript();
};
