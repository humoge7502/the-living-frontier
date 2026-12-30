#include "LFGameHUDWidget.h"
#include "LFGameplay.h"

#include "Blueprint/WidgetTree.h"
#include "Components/AudioComponent.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "LFAutoTestReporter.h"
#include "LFClientSettings.h"
#include "LFDiscoverySite.h"
#include "LFPersistenceComponent.h"
#include "LFMissionComponent.h"
#include "LFStructure.h"
#include "GameFramework/PlayerState.h"
#include "LFResourceNode.h"
#include "LFWorkbench.h"
#include "LFVendorTerminal.h"
#include "LFWorldEventDirector.h"
#include "LivingFrontierCharacter.h"
#include "Sound/SoundBase.h"

namespace
{
	UTextBlock* MakeLabel(UWidgetTree* Tree, UVerticalBox* Parent, const FString& InitialText)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Text->SetText(FText::FromString(InitialText));
		FSlateFontInfo Font = Text->GetFont();
		Font.Size = 22;
		// 1px dark glyph outline: the labels sit directly over bright sky, pale props and lit
		// terrain and washed out in the T-212/T-215 visual reviews. An outline keeps them
		// legible without a screen-sized translucent backing panel (see the note above).
		Font.OutlineSettings.OutlineSize = 1;
		Font.OutlineSettings.OutlineColor = FLinearColor(0.f, 0.f, 0.f, 0.85f);
		Text->SetFont(Font);
		Text->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
		Parent->AddChild(Text);
		return Text;
	}
}

float ULFGameHUDWidget::GetHudScale()
{
	float Scale = 1.f;
	if (GConfig)
	{
		GConfig->GetFloat(TEXT("LFAccessibility"), TEXT("HudScale"), Scale, GGameUserSettingsIni);
	}
	return FMath::Clamp(Scale, 0.75f, 2.f);
}

void ULFGameHUDWidget::SetHudScale(float NewScale)
{
	const float Clamped = FMath::Clamp(NewScale, 0.75f, 2.f);
	if (GConfig)
	{
		GConfig->SetFloat(TEXT("LFAccessibility"), TEXT("HudScale"), Clamped, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void ULFGameHUDWidget::ApplyHudScaleNow()
{
	AppliedHudScale = GetHudScale();
	SetRenderTransformPivot(FVector2D(0.f, 0.f));
	SetRenderScale(FVector2D(AppliedHudScale, AppliedHudScale));
}

void ULFGameHUDWidget::ApplySfxVolumeNow()
{
	if (AmbienceComponent)
	{
		AmbienceComponent->SetVolumeMultiplier(0.35f * FLFClientSettings::GetSfxVolume());
	}
	if (MusicComponent)
	{
		MusicComponent->SetVolumeMultiplier(0.22f * FLFClientSettings::GetSfxVolume());
	}
}

void ULFGameHUDWidget::ApplyHudScaleIfChanged()
{
	const float Wanted = GetHudScale();
	if (!FMath::IsNearlyEqual(Wanted, AppliedHudScale))
	{
		AppliedHudScale = Wanted;
		SetRenderTransformPivot(FVector2D(0.f, 0.f));
		SetRenderScale(FVector2D(Wanted, Wanted));
	}
}
void ULFGameHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = Root;

	// NOTE: a translucent UBorder behind the whole column was tried and reverted (T-216): the
	// column auto-sizes to the longest legend line, so the backing became a screen-sized dark
	// rectangle covering ~60% of the view. Contrast comes from the 1px glyph outline in
	// MakeLabel instead.
	UVerticalBox* Stats = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("StatsBox"));
	if (UCanvasPanelSlot* StatsSlot = Cast<UCanvasPanelSlot>(Root->AddChild(Stats)))
	{
		StatsSlot->SetAnchors(FAnchors(0.f, 0.f));
		StatsSlot->SetOffsets(FMargin(24.f, 20.f, 0.f, 0.f));
		StatsSlot->SetAutoSize(true);
	}

	FerriteText = MakeLabel(WidgetTree, Stats, TEXT("Ferrite Shard: 0"));
	HealthText = MakeLabel(WidgetTree, Stats, TEXT("Health: 100 / 100"));
	HealthText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.55f, 0.5f)));
	StaminaText = MakeLabel(WidgetTree, Stats, TEXT("Stamina: 100 / 100"));
	StaminaText->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.9f, 0.55f)));
	LevelText = MakeLabel(WidgetTree, Stats, TEXT("Level 1 (0 XP)"));
	LevelText->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.9f, 1.f)));
	CreditsText = MakeLabel(WidgetTree, Stats, TEXT("Credits: 0"));
	CreditsText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.92f, 0.55f)));
	// Dynamic world event banner (Aether Bloom); empty until the replicated flag turns on.
	WorldEventText = MakeLabel(WidgetTree, Stats, FString());
	WorldEventText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.8f, 0.3f)));
	ScannerText = MakeLabel(WidgetTree, Stats, TEXT("Survey Scanner: not crafted"));

	// Journal progress. Shown even at 0/4 so a new player can see there is something to chart
	// before they own the scanner - the objective should be visible before the tool exists.
	JournalText = MakeLabel(WidgetTree, Stats, TEXT("Sites charted: 0"));
	JournalText->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.95f, 0.85f)));

	// Navigation line. The basin is large and the HUD gave no sense of direction at all: a player
	// could see a beacon but not which way it lay, how far, or whether they were facing it.
	CompassText = MakeLabel(WidgetTree, Stats, TEXT("Heading N 000"));
	CompassText->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.85f, 0.95f)));

	// Onboarding checklist. A new player previously saw stats and a controls line but nothing
	// telling them what to do first; these four steps are derived from the pawn's own replicated
	// state, so they tick off as the loop is completed.
	ObjectivesText = MakeLabel(WidgetTree, Stats, TEXT("OBJECTIVES"));
	ObjectivesText->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.9f, 0.7f)));

	// Shows where the character's state came from, so a player (or QA) can tell at a glance
	// whether this session is backed by the server or running purely in memory.
	PersistText = MakeLabel(WidgetTree, Stats, FString());
	PersistText->SetColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.75f, 0.8f)));

	// Hidden until -lfautotest spawns the reporter; shows the replicated server counters.
	NetTestText = MakeLabel(WidgetTree, Stats, FString());
	NetTestText->SetColorAndOpacity(FSlateColor(FLinearColor(0.4f, 0.9f, 1.f)));
	NetTestText->SetVisibility(ESlateVisibility::Collapsed);

	// Two lines: the single legend was ~215 characters and clipped at the right edge of a
	// 1280x720 frame after "M map |" (T-212/T-215 visual reviews).
	UTextBlock* Controls = MakeLabel(WidgetTree, Stats,
	TEXT("WASD move | Mouse look | Shift sprint | Space jump | E interact | F scan | B build | Shift+B beacon | X demolish | H medkit | P exchange"));
	Controls->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.8f, 0.85f)));
	UTextBlock* PanelControls = MakeLabel(WidgetTree, Stats,
	TEXT("I inventory | M map | C crafting | O social | G guild | K sheet | N settlements | J archive | T trade | Enter chat | Esc settings"));
	PanelControls->SetColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.8f, 0.85f)));

	PromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PromptText"));
	{
		FSlateFontInfo Font = PromptText->GetFont();
		Font.Size = 26;
		PromptText->SetFont(Font);
	}
	PromptText->SetColorAndOpacity(FSlateColor(FLinearColor::Yellow));
	PromptText->SetShadowOffset(FVector2D(2.f, 2.f));
	PromptText->SetVisibility(ESlateVisibility::Hidden);
	if (UCanvasPanelSlot* PromptSlot = Cast<UCanvasPanelSlot>(Root->AddChild(PromptText)))
	{
		PromptSlot->SetAnchors(FAnchors(0.5f, 1.f, 0.5f, 1.f));
		PromptSlot->SetAlignment(FVector2D(0.5f, 1.f));
		PromptSlot->SetOffsets(FMargin(-250.f, -110.f, 250.f, -70.f));
		PromptSlot->SetAutoSize(false);
	}

	// --- Survey archive -------------------------------------------------------
	// Every discovery site already carries a title and a paragraph of lore, but until now the HUD
	// showed only "Sites charted: 2 / 4", so the environmental storytelling was authored and then
	// never displayed. This panel is its reader.
	ArchivePanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ArchivePanel"));
	ArchivePanel->SetBrushColor(FLinearColor(0.02f, 0.05f, 0.07f, 0.92f));
	ArchivePanel->SetPadding(FMargin(24.f, 18.f));
	ArchivePanel->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* ArchiveSlot = Cast<UCanvasPanelSlot>(Root->AddChild(ArchivePanel)))
	{
		ArchiveSlot->SetAnchors(FAnchors(0.5f, 0.5f, 0.5f, 0.5f));
		ArchiveSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ArchiveSlot->SetOffsets(FMargin(-380.f, -260.f, 760.f, 520.f));
		ArchiveSlot->SetAutoSize(false);
	}

	ArchiveEntries = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("ArchiveEntries"));
	ArchivePanel->SetContent(ArchiveEntries);

	ArchiveHeader = MakeLabel(WidgetTree, ArchiveEntries, TEXT("SURVEY ARCHIVE"));
	{
		FSlateFontInfo HeaderFont = ArchiveHeader->GetFont();
		HeaderFont.Size = 28;
		ArchiveHeader->SetFont(HeaderFont);
	}
	ArchiveHeader->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.95f, 0.85f)));

	// --- Discovery toast -----------------------------------------------------
	// A survey that succeeds previously gave the player no visible signal at all - the site turned
	// cyan and the counter ticked up, but nothing said what had been found or what it paid. This
	// is the moment-of-discovery feedback, distinct from the archive which is the record.
	DiscoveryToastText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("DiscoveryToast"));
	{
		FSlateFontInfo ToastFont = DiscoveryToastText->GetFont();
		ToastFont.Size = 22;
		DiscoveryToastText->SetFont(ToastFont);
	}
	DiscoveryToastText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 1.f, 0.95f)));
	DiscoveryToastText->SetShadowOffset(FVector2D(2.f, 2.f));
	DiscoveryToastText->SetAutoWrapText(true);
	DiscoveryToastText->SetJustification(ETextJustify::Center);
	DiscoveryToastText->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* ToastSlot = Cast<UCanvasPanelSlot>(Root->AddChild(DiscoveryToastText)))
	{
		ToastSlot->SetAnchors(FAnchors(0.5f, 0.22f, 0.5f, 0.22f));
		ToastSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ToastSlot->SetOffsets(FMargin(-380.f, -60.f, 380.f, 60.f));
		ToastSlot->SetAutoSize(false);
	}

	// --- Audio ---------------------------------------------------------------
	// Original synthesized set (Art/Source/generate_audio.py -> import_audio.py). Loaded by path so
	// a missing asset is silent rather than a hard failure.
	DiscoveryChimeSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_DiscoveryChime.S_DiscoveryChime"));
	HarvestSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Harvest.S_Harvest"));
	BuildSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Build.S_Build"));
	HurtSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Hurt.S_Hurt"));
	CraftSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Craft.S_Craft"));
	AmbienceSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Ambience.S_Ambience"));
	if (AmbienceSound)
	{
		// One looping drone for the life of the HUD. SpawnSound2D on the widget's world context
		// plays for the local player only, which is what an ambience bed should do.
		AmbienceComponent = UGameplayStatics::SpawnSound2D(this, AmbienceSound, 0.35f * FLFClientSettings::GetSfxVolume());
	}
	// Music bed (T-169): an original 32 s four-chord pad loop, quieter than the ambience so it sits
	// under it. SfxVolume scales both; Sound: Off silences them.
	MusicSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/S_Music.S_Music"));
	if (MusicSound)
	{
		MusicComponent = UGameplayStatics::SpawnSound2D(this, MusicSound, 0.22f * FLFClientSettings::GetSfxVolume());
	}
}

void ULFGameHUDWidget::ShowDiscoveryToast(const FString& SiteId)
{
	if (!DiscoveryToastText)
	{
		return;
	}

	// Resolve the id to the live site so the toast shows the authored title, lore and reward.
	const ALFDiscoverySite* Site = nullptr;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
		{
			if (It->SiteId.ToString() == SiteId)
			{
				Site = *It;
				break;
			}
		}
	}

	const FString Text = Site
		? FString::Printf(TEXT("SURVEYED  -  %s\n%s\n+%d XP    +%d credits    [J] archive"),
			*Site->DisplayName.ToString(), *Site->Lore.ToString(), Site->XpReward, Site->CreditReward)
		: FString::Printf(TEXT("SURVEYED  -  %s"), *SiteId);

	DiscoveryToastText->SetText(FText::FromString(Text));
	DiscoveryToastText->SetVisibility(ESlateVisibility::HitTestInvisible);
	DiscoveryToastRemaining = 6.f;

	const float ChimeVolume = FLFClientSettings::GetSfxVolume();
	if (DiscoveryChimeSound && ChimeVolume > 0.f)
	{
		UGameplayStatics::PlaySound2D(this, DiscoveryChimeSound, ChimeVolume);
	}
}

void ULFGameHUDWidget::ShowRespawnToast(bool bAtBeacon)
{
	if (!DiscoveryToastText)
	{
		return;
	}
	const FString Text = bAtBeacon
		? FString(TEXT("RESPAWNED at your Aether Beacon\nHealth restored."))
		: FString(TEXT("RESPAWNED at the basin landing site\nHealth restored."));
	DiscoveryToastText->SetText(FText::FromString(Text));
	DiscoveryToastText->SetVisibility(ESlateVisibility::HitTestInvisible);
	DiscoveryToastRemaining = 4.f;
	UE_LOG(LogLFGameplay, Log, TEXT("LF HUD: respawn toast shown (%s)"), bAtBeacon ? TEXT("Aether Beacon") : TEXT("basin landing site"));
}

void ULFGameHUDWidget::ShowPrivateMessageToast(const FString& FromName, const FString& Text)
{
	if (!DiscoveryToastText)
	{
		return;
	}
	DiscoveryToastText->SetText(FText::FromString(FormatPrivateMessageToast(FromName, Text)));
	DiscoveryToastText->SetVisibility(ESlateVisibility::HitTestInvisible);
	DiscoveryToastRemaining = 5.f;
}

FString ULFGameHUDWidget::FormatPrivateMessageToast(const FString& FromName, const FString& Text)
{
	return FString::Printf(TEXT("PRIVATE MESSAGE from %s\n%s\n[Enter] opens chat"), *FromName, *Text.TrimStartAndEnd());
}

void ULFGameHUDWidget::ToggleArchive()
{
	if (!ArchivePanel)
	{
		return;
	}

	bArchiveOpen = !bArchiveOpen;
	ArchivePanel->SetVisibility(bArchiveOpen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	// Force a rebuild next tick: reopening a panel whose cache is still valid after a discovery
	// would show the journal as it was when the panel was last drawn.
	ArchiveCachedCount = -1;
}

void ULFGameHUDWidget::RefreshArchive(ALivingFrontierCharacter* Character)
{
	if (!ArchiveEntries || !ArchiveHeader || !Character)
	{
		return;
	}

	// Drop everything except the header, then rebuild one block per charted site. Done only on
	// open or on a journal change, so this cost is never paid per frame.
	for (UWidget* Child : ArchiveEntries->GetAllChildren())
	{
		if (Child && Child != ArchiveHeader)
		{
			ArchiveEntries->RemoveChild(Child);
		}
	}

	const TArray<FString>& Charted = Character->GetDiscoveries();
	ArchiveHeader->SetText(FText::FromString(Charted.Num() > 0
		? FString::Printf(TEXT("SURVEY ARCHIVE  -  %d site(s) charted    [J] close"), Charted.Num())
		: TEXT("SURVEY ARCHIVE    [J] close")));

	if (Charted.Num() == 0)
	{
		UTextBlock* Empty = MakeLabel(WidgetTree, ArchiveEntries,
			TEXT("Nothing charted yet. Craft the Survey Scanner, then press F while looking at a beacon."));
		Empty->SetColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.75f, 0.8f)));
		return;
	}

	// The journal stores ids, not text: display strings belong to the world and can be revised
	// without rewriting every player's saved journal, so resolve them here.
	TMap<FName, const ALFDiscoverySite*> SitesById;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
		{
			SitesById.Add(It->SiteId, *It);
		}
	}

	for (const FString& SiteId : Charted)
	{
		const ALFDiscoverySite* const* Found = SitesById.Find(FName(*SiteId));

		UTextBlock* Title = MakeLabel(WidgetTree, ArchiveEntries,
			Found ? (*Found)->DisplayName.ToString() : SiteId);
		{
			FSlateFontInfo TitleFont = Title->GetFont();
			TitleFont.Size = 24;
			Title->SetFont(TitleFont);
		}
		Title->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.92f, 0.7f)));

		// A journal entry whose site no longer exists in the level is a content change, not a bug,
		// so say that rather than rendering an empty paragraph.
		UTextBlock* Lore = MakeLabel(WidgetTree, ArchiveEntries, Found
			? (*Found)->Lore.ToString()
			: TEXT("(this site is no longer present in the basin)"));
		{
			FSlateFontInfo LoreFont = Lore->GetFont();
			LoreFont.Size = 18;
			Lore->SetFont(LoreFont);
		}
		Lore->SetColorAndOpacity(FSlateColor(FLinearColor(0.78f, 0.83f, 0.88f)));
		Lore->SetAutoWrapText(true);
	}
}

void ULFGameHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	ApplyHudScaleIfChanged();

	ALivingFrontierCharacter* Character = Cast<ALivingFrontierCharacter>(GetOwningPlayerPawn());
	if (!Character)
	{
		return;
	}

	// Diagnostic (T-204): record the first HUD tick that sees a character, with the respawn
	// count at that moment - tells whether the headless harness ticks the HUD at all and
	// whether the tick starts before or after the server authority respawns (check 14).
	{
		static bool bLoggedFirstTick = false;
		if (!bLoggedFirstTick)
		{
			bLoggedFirstTick = true;
			UE_LOG(LogLFGameplay, Log, TEXT("LF HUD: first tick with character %s (respawn count %d)"),
				*Character->GetName(), Character->GetRespawnCount());
		}
	}

	FerriteText->SetText(FText::FromString(
		FString::Printf(TEXT("Ferrite Shard: %d   |   Field Medkit: %d (H use)"),
			Character->GetResourceCount(TEXT("FerriteShard")),
			Character->GetResourceCount(TEXT("Medkit")))));

	// Harvest tick: the replicated count rising is the one signal every machine shares, so the
	// sound hangs off it rather than off the server-only harvest function (which would leave
	// clients silent). A restored or reset count is never treated as a harvest.
	{
		const int32 FerriteNow = Character->GetResourceCount(TEXT("FerriteShard"));
		const int32 FerriteBefore = FerriteCountSeen;
		if (FerriteCountSeen >= 0 && FerriteNow > FerriteCountSeen && HarvestSound)
		{
			const float SfxVolume = FLFClientSettings::GetSfxVolume();
			if (SfxVolume > 0.f)
			{
				UGameplayStatics::PlaySound2D(this, HarvestSound, SfxVolume);
			}
		}
		FerriteCountSeen = FerriteNow;

		// Craft tick: a Field Medkit appearing while Ferrite Shard fell is the workbench recipe
		// (2 ferrite -> 1 medkit), not a supply-terminal purchase (which spends credits), and the
		// Survey Scanner turning online is the other crafted item. Both are shared replicated state.
		{
			const int32 MedkitNow = Character->GetResourceCount(TEXT("Medkit"));
			const bool bCraftedMedkit = MedkitCountSeen >= 0 && MedkitNow > MedkitCountSeen
				&& FerriteBefore >= 0 && FerriteNow < FerriteBefore;
			const int32 ScannerNow = Character->HasScanner() ? 1 : 0;
			const bool bNewScanner = ScannerSeen == 0 && ScannerNow == 1;
			if ((bCraftedMedkit || bNewScanner) && CraftSound)
			{
				const float CraftVolume = FLFClientSettings::GetSfxVolume();
				if (CraftVolume > 0.f)
				{
					UGameplayStatics::PlaySound2D(this, CraftSound, CraftVolume);
				}
			}
			MedkitCountSeen = MedkitNow;
			ScannerSeen = ScannerNow;
		}
	}
	// Build tick: the replicated structures-built count rising means a structure completed. Hanging
	// the sound off this shared count (as the harvest tick does) lets the host and every client
	// hear the build, where a play call in the server-only build path would only reach the host.
	{
		const int32 BuiltNow = Character->GetStructuresBuilt();
		if (StructuresBuiltSeen >= 0 && BuiltNow > StructuresBuiltSeen && BuildSound)
		{
			const float SfxVolume = FLFClientSettings::GetSfxVolume();
			if (SfxVolume > 0.f)
			{
				UGameplayStatics::PlaySound2D(this, BuildSound, SfxVolume);
			}
		}
		StructuresBuiltSeen = BuiltNow;
	}
	if (HealthText)
	{
		HealthText->SetText(FText::FromString(
			FString::Printf(TEXT("Health: %d / %d"), Character->GetHealth(), Character->GetMaxHealth())));

		// Damage flash: a fall in the replicated health is the one signal of being hit every
		// machine shares (the damage itself is server-only). The readout blinks bright red for a
		// moment so a hit reads even when the player is looking away from the bar.
		const int32 HealthNow = Character->GetHealth();
		if (HealthSeen >= 0 && HealthNow < HealthSeen)
		{
			HealthFlashRemaining = 0.35f;
			const float HurtVolume = FLFClientSettings::GetSfxVolume();
			if (HurtSound && HurtVolume > 0.f)
			{
				UGameplayStatics::PlaySound2D(this, HurtSound, HurtVolume);
			}
		}
		HealthSeen = HealthNow;

		if (HealthFlashRemaining > 0.f)
		{
			HealthFlashRemaining -= InDeltaTime;
			HealthText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.15f, 0.1f)));
		}
		else
		{
			HealthText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.55f, 0.5f)));
		}
	}
	// Death/respawn notice (T-179): the replicated RespawnCount rises once per death; the toast
	// says where the character stood back up (the HUD never sees health reach 0 because the
	// server restores it in the same call as the teleport).
	{
		const int32 RespawnNow = Character->GetRespawnCount();
		if (RespawnCountSeen >= 0 && RespawnNow > RespawnCountSeen)
		{
			ShowRespawnToast(Character->WasLastRespawnAtBeacon());
		}
		RespawnCountSeen = RespawnNow;
	}
	if (StaminaText)
	{
		StaminaText->SetText(FText::FromString(
			FString::Printf(TEXT("Stamina: %.0f / %.0f"), Character->GetStamina(), Character->GetMaxStamina())));
	}
	if (CreditsText)
	{
		CreditsText->SetText(FText::FromString(
			FString::Printf(TEXT("Credits: %d"), Character->GetCredits())));
	}
	if (LevelText)
	{
		const int32 ToNext = Character->GetXpToNextLevel();
		LevelText->SetText(FText::FromString(ToNext > 0
			? FString::Printf(TEXT("Level %d  (%d XP to go)"), Character->GetProgressionLevel(), ToNext)
			: FString::Printf(TEXT("Level %d  (max)"), Character->GetProgressionLevel())));
	}
	if (WorldEventText)
	{
		const ALFWorldEventDirector* Director = ALFWorldEventDirector::Find(this);
		FString EventLine;
		if (Director && Director->IsBloomActive())
		{
			EventLine = FString::Printf(TEXT("WORLD EVENT: Aether Bloom - Ferrite yield x2  (%.0f s left)"), Director->GetBloomRemaining());
		}
		else if (Director && Director->IsSalvageRushActive())
		{
			EventLine = FString::Printf(TEXT("WORLD EVENT: Salvage Rush - Harvest credits x2  (%.0f s left)"), Director->GetSalvageRemaining());
		}
		else if (Director && Director->GetNextEventIn() > 0.f)
		{
			EventLine = FString::Printf(TEXT("NEXT WORLD EVENT in %.0f s"), Director->GetNextEventIn());
		}
		WorldEventText->SetText(FText::FromString(EventLine));
	}
	if (PersistText)
	{
		// The component only exists on the server; clients show the replicated result instead of
		// a status, so hide the line rather than printing a misleading "disabled".
		const ULFPersistenceComponent* Persistence = Character->GetPersistence();
		if (Persistence && Persistence->GetState() != ELFPersistenceState::Disabled)
		{
			PersistText->SetVisibility(ESlateVisibility::HitTestInvisible);
			PersistText->SetText(FText::FromString(
				FString::Printf(TEXT("%s"), *Persistence->GetStatusText())));
		}
		else
		{
			PersistText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	ScannerText->SetText(FText::FromString(Character->HasScanner()
		? TEXT("Survey Scanner: ONLINE (extended interact range)")
		: TEXT("Survey Scanner: not crafted — Workbench needs 3x Ferrite")));

	if (JournalText)
	{
		// Count the sites actually present in the level rather than hard-coding 4, so the
		// denominator stays correct when the basin gains or loses discovery sites.
		int32 TotalSites = 0;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
			{
				++TotalSites;
			}
		}
		const int32 ChartedNow = Character->GetDiscoveryCount();
		// When every site is charted, say so: the compass's "uncharted signal" hint has gone away.
		const FString JournalLine = TotalSites > 0
			? (ChartedNow >= TotalSites
				? FString::Printf(TEXT("Sites charted: %d / %d (all charted)"), ChartedNow, TotalSites)
				: FString::Printf(TEXT("Sites charted: %d / %d"), ChartedNow, TotalSites))
			: FString::Printf(TEXT("Sites charted: %d"), ChartedNow);
		JournalText->SetText(FText::FromString(JournalLine));
	}

	if (CompassText)
	{
		// Heading from the pawn's body facing (not the camera): the camera can look around while
		// the player stands still, and a compass must follow where the character is pointed.
		const float Yaw = FMath::Fmod(Character->GetActorRotation().Yaw + 360.f, 360.f);
		static const TCHAR* const Cardinals[] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
		const int32 Sector = FMath::RoundToInt(Yaw / 45.f) % 8;

		FString Line = FString::Printf(TEXT("Heading %s %03.0f"), Cardinals[Sector], Yaw);

		// Nearest charted site and nearest still-uncharted signal. The uncharted one is
		// deliberately not named - navigation must not spoil what the survey is meant to reveal.
		const ALFDiscoverySite* NearestCharted = nullptr;
		float BestCharted = TNumericLimits<float>::Max();
		float BestUncharted = TNumericLimits<float>::Max();
		FVector UnchartedLocation = FVector::ZeroVector;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
			{
				const float Dist = FVector::Dist2D(It->GetActorLocation(), Character->GetActorLocation());
				if (Character->HasDiscovered(It->SiteId))
				{
					if (Dist < BestCharted)
					{
						BestCharted = Dist;
						NearestCharted = *It;
					}
				}
				else if (Dist < BestUncharted)
				{
					BestUncharted = Dist;
					UnchartedLocation = It->GetActorLocation();
				}
			}
		}

		if (NearestCharted)
		{
			// Bearing relative to the pawn's facing: 0 = straight ahead, positive = to the right.
			const FVector To = NearestCharted->GetActorLocation() - Character->GetActorLocation();
			const float Bearing = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
			const float Relative = FMath::UnwindDegrees(Bearing - Character->GetActorRotation().Yaw);
			Line += FString::Printf(TEXT("   |   %s  %.0fm  %+.0f deg"),
				*NearestCharted->DisplayName.ToString(), BestCharted / 100.f, Relative);
		}
		if (BestUncharted < TNumericLimits<float>::Max())
		{
			// Cardinal bearing to the signal (same N/E/S/W mapping as the heading above), so the
			// distance hint also tells the player which way to walk. The site stays unnamed.
			const FVector ToSignal = UnchartedLocation - Character->GetActorLocation();
			const float SignalYaw = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(ToSignal.Y, ToSignal.X)) + 360.f, 360.f);
			const int32 SignalSector = FMath::RoundToInt(SignalYaw / 45.f) % 8;
			Line += FString::Printf(TEXT("   |   uncharted signal %s %.0fm"), Cardinals[SignalSector], BestUncharted / 100.f);
		}
		// Nearest Aether Beacon this player owns: the anchor DieAndRespawn will pick. Showing the
		// distance is a navigation aid back to it (the marker is drawn on the map as a cyan B).
		float BestOwnBeacon = TNumericLimits<float>::Max();
		FVector OwnBeaconLocation = FVector::ZeroVector;
		if (UWorld* BeaconWorld = GetWorld())
		{
			const FString BeaconOwnerId = ULFPersistenceComponent::MakeCharacterId(
				Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : Character->GetName());
			for (TActorIterator<ALFStructure> It(BeaconWorld); It; ++It)
			{
				if (It->IsConstructionComplete() && It->GetStructureType() == ELFStructureType::Beacon
					&& It->GetOwnerId() == BeaconOwnerId)
				{
					const float BeaconDist = FVector::Dist2D(It->GetActorLocation(), Character->GetActorLocation());
					if (BeaconDist < BestOwnBeacon)
					{
						BestOwnBeacon = BeaconDist;
						OwnBeaconLocation = It->GetActorLocation();
					}
				}
			}
		}
		if (BestOwnBeacon < TNumericLimits<float>::Max())
		{
			const FVector ToBeacon = OwnBeaconLocation - Character->GetActorLocation();
			const float BeaconYaw = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(ToBeacon.Y, ToBeacon.X)) + 360.f, 360.f);
			const int32 BeaconSector = FMath::RoundToInt(BeaconYaw / 45.f) % 8;
			Line += FString::Printf(TEXT("   |   respawn beacon %s %.0fm"), Cardinals[BeaconSector], BestOwnBeacon / 100.f);
		}
		// Nearest construction-complete non-Beacon structure this character owns: the return-home
		// hint to their outpost. The settlement registry is server-side and its array is not
		// replicated, so read the owned ALFStructure actors every client already receives.
		float BestOutpost = TNumericLimits<float>::Max();
		FVector OutpostLocation = FVector::ZeroVector;
		if (UWorld* OutpostWorld = GetWorld())
		{
			const FString OutpostOwnerId = ULFPersistenceComponent::MakeCharacterId(
				Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : Character->GetName());
			for (TActorIterator<ALFStructure> It(OutpostWorld); It; ++It)
			{
				if (It->IsConstructionComplete() && It->GetStructureType() != ELFStructureType::Beacon
					&& It->GetOwnerId() == OutpostOwnerId)
				{
					const float OutpostDist = FVector::Dist2D(It->GetActorLocation(), Character->GetActorLocation());
					if (OutpostDist < BestOutpost)
					{
						BestOutpost = OutpostDist;
						OutpostLocation = It->GetActorLocation();
					}
				}
			}
		}
		if (BestOutpost < TNumericLimits<float>::Max())
		{
			const FVector ToOutpost = OutpostLocation - Character->GetActorLocation();
			const float OutpostYaw = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(ToOutpost.Y, ToOutpost.X)) + 360.f, 360.f);
			const int32 OutpostSector = FMath::RoundToInt(OutpostYaw / 45.f) % 8;
			Line += FString::Printf(TEXT("   |   nearest outpost %s %.0fm"), Cardinals[OutpostSector], BestOutpost / 100.f);
		}
		// Nearest supply kiosk (the two ALFVendorTerminal actors by the workbench): a find-it hint so
		// a new player can locate the medkit and Ferrite-cache kiosks from the compass line.
		float BestVendor = TNumericLimits<float>::Max();
		FVector VendorLocation = FVector::ZeroVector;
		if (UWorld* VendorWorld = GetWorld())
		{
			for (TActorIterator<ALFVendorTerminal> It(VendorWorld); It; ++It)
			{
				const float VendorDist = FVector::Dist2D(It->GetActorLocation(), Character->GetActorLocation());
				if (VendorDist < BestVendor)
				{
					BestVendor = VendorDist;
					VendorLocation = It->GetActorLocation();
				}
			}
		}
		if (BestVendor < TNumericLimits<float>::Max())
		{
			const FVector ToVendor = VendorLocation - Character->GetActorLocation();
			const float VendorYaw = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(ToVendor.Y, ToVendor.X)) + 360.f, 360.f);
			const int32 VendorSector = FMath::RoundToInt(VendorYaw / 45.f) % 8;
			Line += FString::Printf(TEXT("   |   supply kiosk %s %.0fm"), Cardinals[VendorSector], BestVendor / 100.f);
		}

		CompassText->SetText(FText::FromString(Line));
	}

	if (ObjectivesText)
	{
		// Derived from replicated pawn state only, so host and clients show the same checklist.
		const int32 Ferrite = Character->GetResourceCount(TEXT("FerriteShard"));
		const bool bHasScanner = Character->HasScanner();
		const int32 Built = Character->GetStructuresBuilt();
		const int32 Charted = Character->GetDiscoveryCount();

		// "Gather 3 Ferrite" is complete once the scanner is owned too: crafting spends the ferrite,
		// and a checklist that unticks itself after the player uses it would be confusing.
		FString Obj = TEXT("OBJECTIVES\n");
		Obj += (Ferrite >= 3 || bHasScanner)
			? TEXT("[x] Gather 3 Ferrite\n")
			: FString::Printf(TEXT("[ ] Gather 3 Ferrite (%d/3)\n"), Ferrite);
		Obj += bHasScanner
			? TEXT("[x] Craft the Survey Scanner\n")
			: TEXT("[ ] Craft the Survey Scanner (workbench, 3 Ferrite)\n");
		Obj += Charted >= 1 ? TEXT("[x] Survey a site with [F]\n") : TEXT("[ ] Survey a site with [F]\n");
		Obj += Built >= 1 ? TEXT("[x] Build a structure with [B]\n") : TEXT("[ ] Build a structure with [B]\n");
		// Aether Beacon objective: counted from the replicated structures this player owns, so the
		// checklist ticks the moment the beacon is built (host and clients agree).
		int32 OwnBeacons = 0;
		if (UWorld* ObjWorld = Character->GetWorld())
		{
			const FString ObjOwnerId = ULFPersistenceComponent::MakeCharacterId(
				Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : Character->GetName());
			for (TActorIterator<ALFStructure> It(ObjWorld); It; ++It)
			{
				if (*It && It->IsConstructionComplete() && It->GetStructureType() == ELFStructureType::Beacon
					&& It->GetOwnerId() == ObjOwnerId)
				{
					++OwnBeacons;
				}
			}
		}
		Obj += OwnBeacons >= 1
			? TEXT("[x] Build an Aether Beacon with [Shift+B]\n")
			: TEXT("[ ] Build an Aether Beacon with [Shift+B] (5 Ferrite)\n");

		// Longer-term milestones: derived from the same replicated state, so host and clients agree.
		const int32 Level = Character->GetProgressionLevel();
		Obj += Charted >= 3
			? TEXT("[x] Chart 3 survey sites\n")
			: FString::Printf(TEXT("[ ] Chart 3 survey sites (%d/3)\n"), Charted);
		Obj += Built >= 3
			? TEXT("[x] Build 3 structures\n")
			: FString::Printf(TEXT("[ ] Build 3 structures (%d/3)\n"), Built);
		Obj += Level >= 5 ? TEXT("[x] Reach level 5\n") : FString::Printf(TEXT("[ ] Reach level 5 (level %d)\n"), Level);
		const TArray<FString>& DoneMissions = Character->GetCompletedMissions();
		if (DoneMissions.Num() > 0)
		{
			const FString& LastId = DoneMissions.Last();
			FString LastTitle = LastId;
			int32 LastCredits = 0;
			int32 LastXp = 0;
			for (const FLFMissionDef& Def : ULFMissionComponent::GetMissionDefs())
			{
				if (Def.Id == LastId)
				{
					LastTitle = Def.Title;
					LastCredits = Def.RewardCredits;
					LastXp = Def.RewardXp;
					break;
				}
			}
			Obj += FString::Printf(TEXT("\nLast contract: %s (+%d credits, +%d XP)"), *LastTitle, LastCredits, LastXp);
		}
		// Next available contract: the first incomplete mission whose prerequisite is done.
		for (const FLFMissionDef& Def : ULFMissionComponent::GetMissionDefs())
		{
			if (Character->HasCompletedMission(Def.Id))
			{
				continue;
			}
			if (!Def.PrerequisiteId.IsEmpty() && !Character->HasCompletedMission(Def.PrerequisiteId))
			{
				continue;
			}
			Obj += FString::Printf(TEXT("\nNext contract: %s - %s"), *Def.Title, *Def.Objective);
			break;
		}
		ObjectivesText->SetText(FText::FromString(Obj));
	}

	AActor* Target = Character->TraceInteractTarget();
	FString Prompt;
	if (Cast<ALFResourceNode>(Target))
	{
		Prompt = TEXT("[E] Harvest Ferrite");
	}
	else if (Cast<ALFWorkbench>(Target))
	{
		Prompt = Character->HasScanner() ? TEXT("Survey Scanner already crafted") : TEXT("[E] Craft Survey Scanner (3x Ferrite)");
	}
	else if (const ALFStructure* Structure = Cast<ALFStructure>(Target))
	{
		// A structure prompt: your own buildings can be dismantled with X; other players cannot.
		// This is also where the player learns which structure type they are looking at and who owns
		// it - both are replicated state, read-only here.
		const FString MyOwnerId = ULFPersistenceComponent::MakeCharacterId(
			Character->GetPlayerState() ? Character->GetPlayerState()->GetPlayerName() : Character->GetName());
		// An own Aether Beacon is the respawn anchor (DieAndRespawn picks the nearest owned beacon),
		// so the prompt says so before the player dismantles the thing that sets their respawn point.
		const bool bOwnStructure = Structure->GetOwnerId() == MyOwnerId;
		const bool bBeaconStructure = Structure->GetStructureType() == ELFStructureType::Beacon;
		Prompt = bOwnStructure
			? (bBeaconStructure
				? FString::Printf(TEXT("[X] Demolish %s (your respawn anchor)"), *Structure->GetTypeDisplayName())
				: FString::Printf(TEXT("[X] Demolish %s"), *Structure->GetTypeDisplayName()))
			: FString::Printf(TEXT("%s owned by %s"), *Structure->GetTypeDisplayName(), *Structure->GetOwnerCharacterName());
	}
	else if (const ALFVendorTerminal* Vendor = Cast<ALFVendorTerminal>(Target))
	{
		Prompt = Vendor->bSellsFerrite
			? FString::Printf(TEXT("[E] Buy Ferrite cache (%d Ferrite Shard for %d credits)"), Vendor->FerriteAmount, Vendor->FerritePrice)
			: FString::Printf(TEXT("[E] Buy Field Medkit (%d credits, %d/%d carried)"),
				Vendor->MedkitPrice, Character->GetResourceCount(FName(TEXT("Medkit"))), Vendor->MaxMedkits);
	}

	// Survey prompt takes precedence over the hand-interact prompt: if the player is looking at
	// something chartable that is the more interesting verb, and the two traces run over
	// different ranges so both can be true at once.
	if (Character->HasScanner())
	{
		if (ALFDiscoverySite* Site = Cast<ALFDiscoverySite>(Character->TraceScannableTarget()))
		{
			Prompt = Character->HasDiscovered(Site->SiteId)
				? FString::Printf(TEXT("%s — already charted"), *Site->DisplayName.ToString())
				: FString::Printf(TEXT("[F] Survey: %s"), *Site->DisplayName.ToString());
		}
	}

	PromptText->SetVisibility(Prompt.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	if (!Prompt.IsEmpty())
	{
		PromptText->SetText(FText::FromString(Prompt));
	}

	// Rebuild the archive only while it is open, and only when the journal size changed under it.
	// RefreshArchive removes and re-creates a text block per entry, so running it unconditionally
	// every frame would churn the widget tree for a panel nobody is reading.
	if (bArchiveOpen && ArchiveCachedCount != Character->GetDiscoveryCount())
	{
		ArchiveCachedCount = Character->GetDiscoveryCount();
		RefreshArchive(Character);
	}

	// A new journal entry is the moment a discovery lands, however it was recorded (a fresh scan or
	// a replicated record), so the toast hangs off the journal size rather than off the scan call.
	// That keeps server-host and remote-client feedback identical and does not depend on the
	// client having been the one to fire the scan.
	const int32 JournalNow = Character->GetDiscoveryCount();
	if (DiscoveryCountSeen < 0)
	{
		// First tick: a restored journal arriving from the backend must not replay as a burst of
		// toasts for discoveries the player made in an earlier session.
		DiscoveryCountSeen = JournalNow;
	}
	else if (JournalNow > DiscoveryCountSeen)
	{
		DiscoveryCountSeen = JournalNow;
		const TArray<FString>& Entries = Character->GetDiscoveries();
		if (Entries.Num() > 0)
		{
			ShowDiscoveryToast(Entries.Last());
		}
	}
	if (DiscoveryToastRemaining > 0.f && DiscoveryToastText)
	{
		DiscoveryToastRemaining -= InDeltaTime;
		if (DiscoveryToastRemaining <= 0.f)
		{
			DiscoveryToastText->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// -lfautotest: display the server-authored counters. A client shows values it cannot write.
	if (NetTestText)
	{
		const ALFAutoTestReporter* Reporter = Cast<ALFAutoTestReporter>(
			UGameplayStatics::GetActorOfClass(GetWorld(), ALFAutoTestReporter::StaticClass()));
		if (Reporter)
		{
			NetTestText->SetVisibility(ESlateVisibility::HitTestInvisible);
			NetTestText->SetText(FText::FromString(FString::Printf(
				TEXT("NET TEST | server ticks: %d | harvests: %d | authority: %d pass / %d fail"),
				Reporter->ServerTicks, Reporter->ServerHarvests,
				Reporter->AuthorityChecksPassed, Reporter->AuthorityChecksFailed)));
		}
	}
}
