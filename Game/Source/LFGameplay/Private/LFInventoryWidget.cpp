#include "LFInventoryWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "LFWidgetStyle.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "LivingFrontierCharacter.h"
#include "EngineUtils.h"
#include "LFStructure.h"
#include "LFPersistenceComponent.h"
#include "GameFramework/PlayerState.h"

namespace
{
	/** Human-readable name for a resource id; unknown ids are shown as their raw id. */
	FString ResourceDisplayName(const FName& Id)
	{
		if (Id == FName(TEXT("FerriteShard")))
		{
			return TEXT("Ferrite Shard");
		}
		if (Id == FName(TEXT("Medkit")))
		{
			return TEXT("Field Medkit");
		}
		return Id.ToString();
	}
}

void ULFInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("InventoryRoot"));
	WidgetTree->RootWidget = Root;

	Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("InventoryPanel"));
	Panel->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.06f, 0.95f));
	Panel->SetPadding(FMargin(18.f));
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Panel)))
	{
		PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PanelSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PanelSlot->SetAutoSize(true);
		PanelSlot->SetPosition(FVector2D(0.f, 0.f));
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("InventoryBox"));
	Panel->SetContent(Box);
	LFApplyFramedGlassPanel(WidgetTree, Root, Panel);

	auto AddText = [this, Box](const FString& Text, int32 Size, const FLinearColor& Color) -> UTextBlock*
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetText(FText::FromString(Text));
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = Size;
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Box->AddChildToVerticalBox(Block);
		return Block;
	};

	AddText(TEXT("INVENTORY & FIELD RECORD"), 22, FLinearColor(0.85f, 0.95f, 1.f));
	AddText(TEXT("I closes this panel. Values are server-authoritative."), 10, FLinearColor(0.6f, 0.7f, 0.75f));
	InventoryText = AddText(FString(), 13, FLinearColor(0.86f, 0.92f, 0.96f));

	SetVisibility(ESlateVisibility::Collapsed);
}

void ULFInventoryWidget::SetPanelOpen(bool bOpen)
{
	bPanelOpen = bOpen;
	if (bOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
	SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULFInventoryWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bPanelOpen)
	{
		Refresh(Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn()));
	}
}

void ULFInventoryWidget::Refresh(ALivingFrontierCharacter* Character)
{
	if (!InventoryText)
	{
		return;
	}

	FString Text;
	if (!Character)
	{
		Text = TEXT("No local character yet.");
	}
	else
	{
		Text += FString::Printf(TEXT("Credits: %d\n"), Character->GetCredits());
		Text += FString::Printf(TEXT("Level %d  |  XP %d (%d to next level)\n"),
			Character->GetProgressionLevel(), Character->GetXp(), Character->GetXpToNextLevel());
		Text += FString::Printf(TEXT("Survey Scanner: %s\n"),
			Character->HasScanner() ? TEXT("crafted") : TEXT("not crafted"));

		// Standing structures this character owns (replicated ALFStructure state), so the inventory
		// also shows the player what they have built: habitats and Aether Beacons, read-only.
		int32 OwnHabitats = 0;
		int32 OwnBeacons = 0;
		if (UWorld* InvWorld = Character->GetWorld())
		{
			const FString OwnerId = ULFPersistenceComponent::MakeCharacterId(
				Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : Character->GetName());
			for (TActorIterator<ALFStructure> It(InvWorld); It; ++It)
			{
				if (*It && It->IsConstructionComplete() && It->GetOwnerId() == OwnerId)
				{
					if (It->GetStructureType() == ELFStructureType::Beacon) { ++OwnBeacons; } else { ++OwnHabitats; }
				}
			}
		}
		Text += FString::Printf(TEXT("Your structures: %d habitat(s), %d Aether Beacon(s)\n\n"), OwnHabitats, OwnBeacons);

		Text += TEXT("RESOURCES\n");
		int32 Shown = 0;
		for (const FLFInventoryEntry& Entry : Character->GetInventory())
		{
			if (Entry.Count > 0)
			{
				Text += FString::Printf(TEXT("  %s x%d\n"), *ResourceDisplayName(Entry.ResourceId), Entry.Count);
				++Shown;
			}
		}
		if (Shown == 0)
		{
			Text += TEXT("  (no resources gathered yet)\n");
		}
	}

	if (Text != LastText)
	{
		LastText = Text;
		InventoryText->SetText(FText::FromString(Text));
	}
}
