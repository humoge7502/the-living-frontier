#include "LFAutoTestReporter.h"

#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "RHIGlobals.h"
#include "LFDiscoverySite.h"
#include "LFClientSettings.h"
#include "LFChatRelay.h"
#include "LFGameHUDWidget.h"
#include "LFGuildWidget.h"
#include "LFMarketWidget.h"
#include "LFGameplay.h"
#include "LFLandingHUD.h"
#include "LFMissionComponent.h"
#include "LFPlayerController.h"
#include "LFPersistenceComponent.h"
#include "LFResourceNode.h"
#include "LFSettlementRegistry.h"
#include "LFStructure.h"
#include "LFVendorTerminal.h"
#include "LFTradeSession.h"
#include "LivingFrontierCharacter.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

ALFAutoTestReporter::ALFAutoTestReporter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true; // test hook: every client must see the counters
	SetCanBeDamaged(false);
	SetActorHiddenInGame(true);
}

void ALFAutoTestReporter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ALFAutoTestReporter, ServerTicks);
	DOREPLIFETIME(ALFAutoTestReporter, ServerHarvests);
	DOREPLIFETIME(ALFAutoTestReporter, AuthorityChecksPassed);
	DOREPLIFETIME(ALFAutoTestReporter, AuthorityChecksFailed);
	DOREPLIFETIME(ALFAutoTestReporter, RpcProbeAimPoint);
	DOREPLIFETIME(ALFAutoTestReporter, bRpcProbeActive);
	DOREPLIFETIME(ALFAutoTestReporter, RpcProbePassed);
	DOREPLIFETIME(ALFAutoTestReporter, RpcProbeFailed);
	DOREPLIFETIME(ALFAutoTestReporter, bDemolishProbeActive);
	DOREPLIFETIME(ALFAutoTestReporter, DemolishProbeAimPoint);
	DOREPLIFETIME(ALFAutoTestReporter, DemolishProbePassed);
	DOREPLIFETIME(ALFAutoTestReporter, DemolishProbeFailed);
	DOREPLIFETIME(ALFAutoTestReporter, BuildChecksPassed);
	DOREPLIFETIME(ALFAutoTestReporter, BuildChecksFailed);
	DOREPLIFETIME(ALFAutoTestReporter, DemolishChecksPassed);
	DOREPLIFETIME(ALFAutoTestReporter, DemolishChecksFailed);
	DOREPLIFETIME(ALFAutoTestReporter, TradeChecksPassed);
	DOREPLIFETIME(ALFAutoTestReporter, TradeChecksFailed);
	DOREPLIFETIME(ALFAutoTestReporter, bTradeWireProbeActive);
	DOREPLIFETIME(ALFAutoTestReporter, TradeWireProbePassed);
	DOREPLIFETIME(ALFAutoTestReporter, TradeWireProbeFailed);
	DOREPLIFETIME(ALFAutoTestReporter, TradeWireStep);
	DOREPLIFETIME(ALFAutoTestReporter, TradeAcceptWireProbePassed);
	DOREPLIFETIME(ALFAutoTestReporter, TradeAcceptWireProbeFailed);
	DOREPLIFETIME(ALFAutoTestReporter, TradeCancelWireProbePassed);
	DOREPLIFETIME(ALFAutoTestReporter, TradeCancelWireProbeFailed);
	DOREPLIFETIME(ALFAutoTestReporter, WorldStructuresRestored);
	DOREPLIFETIME(ALFAutoTestReporter, ChatWireStep);
	DOREPLIFETIME(ALFAutoTestReporter, ChatProbeTarget);
	DOREPLIFETIME(ALFAutoTestReporter, ChatWireProbePassed);
	DOREPLIFETIME(ALFAutoTestReporter, ChatWireProbeFailed);
	DOREPLIFETIME(ALFAutoTestReporter, ChatRefusalsPassed);
	DOREPLIFETIME(ALFAutoTestReporter, ChatRefusalsFailed);
	DOREPLIFETIME(ALFAutoTestReporter, SprintWireStep);
	DOREPLIFETIME(ALFAutoTestReporter, SprintWireProbePassed);
	DOREPLIFETIME(ALFAutoTestReporter, SprintWireProbeFailed);
}

void ALFAutoTestReporter::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority())
	{
		return;
	}

	// One-shot, server-only proof of the interaction gate. Delayed so a client can connect first
	// and observe the resulting counter change arrive over the wire.
	GetWorldTimerManager().SetTimer(SelfCheckTimer, this, &ALFAutoTestReporter::RunAuthoritySelfCheck, 8.f, false);

	// The RPC probe needs a *remote* pawn, so it waits for one instead of running on a timer from
	// the start; a listen server's own local player would not exercise the wire path.
	GetWorldTimerManager().SetTimer(RpcProbeTimer, this, &ALFAutoTestReporter::ArmRpcProbe, 10.f, false);

	// Discovery self-check runs a little after the harvest check so the two do not teleport the
	// pawn simultaneously and invalidate each other's range assumptions.
	GetWorldTimerManager().SetTimer(DiscoveryCheckTimer, this, &ALFAutoTestReporter::RunDiscoverySelfCheck, 14.f, false);

	// Last of the checks: it moves the pawn to a fresh spot and waits on the 2s save debounce,
	// so running it before the others would put a teleport in the middle of their range checks.
	GetWorldTimerManager().SetTimer(BuildCheckTimer, this, &ALFAutoTestReporter::RunBuildPersistSelfCheck, 22.f, false);
}

void ALFAutoTestReporter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Performance instrumentation (Gate E: performance is measured). The engine's own frame delta
	// for this process; with -nullrhi this is simulation/network cost only, NOT rendering, and the
	// summary says so in its label.
	PerfFrameSamplesMs.Add(DeltaSeconds * 1000.f);
	PerfElapsedSeconds += DeltaSeconds;
	PerfLogAccumulator += DeltaSeconds;
	if (PerfLogAccumulator >= 10.f)
	{
		PerfLogAccumulator = 0.f;
		LogPerformanceSummary();
	}

	if (!HasAuthority())
	{
		// Client-side authority proof: a client process attempting a direct inventory write must be
		// refused by the HasAuthority guard, and its own read must not move. Run once, then report.
		if (!bClientWriteChecked)
		{
			if (ALivingFrontierCharacter* ClientPawn = Cast<ALivingFrontierCharacter>(
				UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				// Only latch once the pawn actually exists. Setting the flag before this lookup
				// meant a client whose first tick ran before its pawn was replicated skipped the
				// check forever (observed: "1 of 2 client(s) reported a refused write").
				bClientWriteChecked = true;

				static const FName ProbeId(TEXT("FerriteShard"));
				const int32 BeforeWrite = ClientPawn->GetResourceCount(ProbeId);
				ClientPawn->AddResource(ProbeId, 99);
				const int32 AfterWrite = ClientPawn->GetResourceCount(ProbeId);
				if (AfterWrite == BeforeWrite)
				{
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: authority check 3 pass - client-side inventory write ignored (%d -> %d)."),
						BeforeWrite, AfterWrite);
				}
				else
				{
					UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: AUTHORITY CHECK 3 FAILED - client mutated its own inventory (%d -> %d)."),
						BeforeWrite, AfterWrite);
				}
			}
		}

		// RPC probe: when the server has aimed this client's pawn at a node and armed the probe,
		// fire the *real* interact verb. This is what sends ServerInteract over the wire; a build
		// where the RPC never arrives cannot produce the server-side harvest the server checks for.
		// Aim the local controller at the replicated probe target every tick while armed. The
		// client's own view rotation is what its ServerMove sends to the server; the server's
		// KeepProbeAimed alone can be overwritten by that same ServerMove just before the
		// ServerInteract RPC is processed, which used to make shot 1 resolve 'none' (KI-027 family).
		if (bRpcProbeActive && !bRpcProbeFired)
		{
			if (APlayerController* LocalPC = UGameplayStatics::GetPlayerController(this, 0))
			{
				if (ALivingFrontierCharacter* LocalPawn = Cast<ALivingFrontierCharacter>(LocalPC->GetPawn()))
				{
					FVector EyeLocation;
					FRotator EyeRotation;
					LocalPawn->GetActorEyesViewPoint(EyeLocation, EyeRotation);
					const FRotator LookAt = (RpcProbeAimPoint - EyeLocation).Rotation();
					LocalPC->SetControlRotation(LookAt);
					LocalPawn->SetActorRotation(LookAt);
				}
			}
		}

		if (bRpcProbeActive && !bRpcProbeFired)
		{
			if (ALivingFrontierCharacter* ClientPawn = Cast<ALivingFrontierCharacter>(
				UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				// Fire a few times over several seconds rather than once. The server arms the probe
				// immediately after teleporting this pawn, and the teleport needs a round trip to
				// reach us; a single shot placed before that arrives traces from the old position
				// and proves nothing (KI-008).
				RpcProbeFireTimer += DeltaSeconds;
				if (RpcProbeFireTimer >= 1.5f)
				{
					RpcProbeFireTimer = 0.f;
					++RpcProbeShots;
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: RPC probe firing Interact() shot %d (net mode %d)."),
						RpcProbeShots, static_cast<int32>(World->GetNetMode()));
					ClientPawn->Interact();
					if (RpcProbeShots >= 4)
					{
						bRpcProbeFired = true;
					}
				}
			}
		}

		// Demolition wire probe: same shape as the harvest probe, but firing the real
		// DemolishStructure() verb so ServerDemolish travels over the wire. The server decides
		// pass/fail from whether its own probe structure was actually destroyed.
		if (bDemolishProbeActive && !bDemolishProbeFired)
		{
			if (ALivingFrontierCharacter* ClientPawn = Cast<ALivingFrontierCharacter>(
				UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				// Aim the local controller at the probe body every tick while the probe is live.
				// The client's own view rotation is what its ServerMove sends to the server; the
				// server's KeepDemolishProbeAimed alone is overwritten by that ServerMove just before
				// the ServerDemolish RPC is processed, so the server-side re-trace resolved the
				// resource node or nothing (KI-027 family). Same fix as the harvest probe above.
				if (APlayerController* LocalPC = UGameplayStatics::GetPlayerController(this, 0))
				{
					FVector EyeLocation;
					FRotator EyeRotation;
					ClientPawn->GetActorEyesViewPoint(EyeLocation, EyeRotation);
					const FRotator LookAt = (DemolishProbeAimPoint - EyeLocation).Rotation();
					LocalPC->SetControlRotation(LookAt);
					ClientPawn->SetActorRotation(LookAt);
				}
				DemolishProbeFireTimer += DeltaSeconds;
				if (DemolishProbeFireTimer >= 1.5f)
				{
					DemolishProbeFireTimer = 0.f;
					++DemolishProbeShots;
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: demolish probe firing DemolishStructure() shot %d (net mode %d)."),
						DemolishProbeShots, static_cast<int32>(World->GetNetMode()));
					ClientPawn->DemolishStructure();
					// Keep firing for as long as the replicated probe is active: the server clears the flag
					// the moment the structure is gone (or when its 30 s deadline settles the probe).
					// Previously this stopped after 4 shots; under a 5-client cold start the first shots
					// could land before the probe structure had replicated and the probe then timed out
					// with the client no longer trying (T-086).
					// (bDemolishProbeFired stays false; bDemolishProbeActive is the stop signal.)
				}
			}
		}

		// Trade wire steps: the client fires the requested trade verb on its own persistence
		// component - the same calls the trade panel's buttons make - so each RPC travels over the
		// wire. The server decides pass/fail from broker state, never from what the client claims.
		if (TradeWireStep != 0)
		{
			if (TradeWireStep != TradeWireStepSeen)
			{
				TradeWireStepSeen = TradeWireStep;
				TradeWireStepShots = 0;
				TradeWireStepTimer = 0.f;
			}

			// A step already fully fired must not re-fire; the server advances the step instead.
			if (TradeWireStepShots < 3)
			{
				if (ALivingFrontierCharacter* ClientPawn = Cast<ALivingFrontierCharacter>(
					UGameplayStatics::GetPlayerPawn(this, 0)))
				{
					TradeWireStepTimer += DeltaSeconds;
					if (TradeWireStepTimer >= 1.5f)
					{
						TradeWireStepTimer = 0.f;
						++TradeWireStepShots;
						ULFPersistenceComponent* Persistence = ClientPawn->GetPersistence();
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: trade wire step %d firing shot %d (net mode %d)."),
							TradeWireStep, TradeWireStepShots, static_cast<int32>(World->GetNetMode()));
						if (Persistence)
						{
							if (TradeWireStep == 1)
							{
								Persistence->ServerRequestTrade(1, 0);
							}
							else if (TradeWireStep == 2)
							{
								Persistence->ServerAcceptTrade();
							}
							else if (TradeWireStep == 3)
							{
								Persistence->ServerCancelTrade();
							}
						}
					}
				}
			}
		}

		// Chat wire step: a sibling of the trade probe, not nested inside it. The two are armed at
		// different times, so nesting would make chat depend on the trade probe still being live.
		if (ChatWireStep != 0 && ChatWireStepFired != ChatWireStep)
		{
			if (ALivingFrontierCharacter* ChatPawn = Cast<ALivingFrontierCharacter>(
				UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				if (ChatWireStep == 1)
				{
					ChatWireStepFired = ChatWireStep;
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: chat wire step 1 - saying the probe marker (net mode %d)."),
						static_cast<int32>(World->GetNetMode()));
					ChatPawn->Say(ChatProbeMarker);
				}
				else if (ChatWireStep == 2 && !ChatProbeTarget.IsEmpty())
				{
					ChatWireStepFired = ChatWireStep;
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: private message wire step 2 - whispering the probe marker to '%s' (net mode %d)."),
						*ChatProbeTarget, static_cast<int32>(World->GetNetMode()));
					ChatPawn->Whisper(ChatProbeTarget, PrivateChatProbeMarker);
				}
			}
		}

		// Sprint wire step (KI-029): the remote client asks for sprint/stop through the player-facing
		// verb, which forwards to the server; the server checks its own copy of the pawn took it.
		if (SprintWireStep != 0 && SprintWireStepFired != SprintWireStep)
		{
			if (ALivingFrontierCharacter* SprintPawn = Cast<ALivingFrontierCharacter>(
				UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				SprintWireStepFired = SprintWireStep;
				const bool bWantsSprint = SprintWireStep == 1;
				UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: sprint wire step %d - RequestSprint(%d) (net mode %d)."),
					SprintWireStep, bWantsSprint ? 1 : 0, static_cast<int32>(World->GetNetMode()));
				SprintPawn->RequestSprint(bWantsSprint);
			}
		}

		// Prove the counter arrived from the server rather than being simulated here.
		if (bTradeWireProbeActive && !bTradeWireProbeFired)
		{
			if (ALivingFrontierCharacter* ClientPawn = Cast<ALivingFrontierCharacter>(
				UGameplayStatics::GetPlayerPawn(this, 0)))
			{
				TradeWireProbeFireTimer += DeltaSeconds;
				if (TradeWireProbeFireTimer >= 1.5f)
				{
					TradeWireProbeFireTimer = 0.f;
					++TradeWireProbeShots;
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: trade wire probe firing ServerRequestTrade(1, 0) shot %d (net mode %d)."),
						TradeWireProbeShots, static_cast<int32>(World->GetNetMode()));
					if (ULFPersistenceComponent* Persistence = ClientPawn->GetPersistence())
					{
						Persistence->ServerRequestTrade(1, 0);
					}
					if (TradeWireProbeShots >= 3)
					{
						bTradeWireProbeFired = true;
					}
				}
			}
		}

		// Prove the counter arrived from the server rather than being simulated here.
		// Print once per second using the replicated value only.
		// Settings panel probe (T-039), client side: drive the real Escape handler and check the
		// widget actually opened and closed. This is the only test that presses that path.
		if (SettingsProbeStage < 5)
		{
			SettingsProbeElapsed += DeltaSeconds;
			if (SettingsProbeStage == 0 && SettingsProbeElapsed >= 4.f)
			{
				SettingsProbeStage = 1;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->HandleEscape();
					if (PC->IsSettingsPanelOpen())
					{
						++SettingsProbePassed;
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: settings probe PASS - Escape opened the settings panel."));
					}
					else
					{
						++SettingsProbeFailed;
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: SETTINGS PROBE FAILED - Escape did not open the settings panel."));
					}
				}
			}
			else if (SettingsProbeStage == 1 && SettingsProbeElapsed >= 5.5f)
			{
				SettingsProbeStage = 2;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->HandleEscape();
					if (!PC->IsSettingsPanelOpen())
					{
						++SettingsProbePassed;
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: settings probe PASS - Escape closed the settings panel."));
					}
					else
					{
						++SettingsProbeFailed;
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: SETTINGS PROBE FAILED - Escape did not close the settings panel."));
					}
				}
			}
			else if (SettingsProbeStage == 2 && SettingsProbeElapsed >= 6.5f)
			{
				SettingsProbeStage = 3;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
					const int32 OriginalLevel = Settings ? Settings->GetOverallScalabilityLevel() : -1;
					PC->ProbeApplyQuality(1);
					const int32 AppliedLevel = Settings ? Settings->GetOverallScalabilityLevel() : -1;
					if (AppliedLevel == 1)
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: settings quality probe PASS - preset 1 applied (level %d -> %d)."),
							OriginalLevel, AppliedLevel);
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: SETTINGS QUALITY PROBE FAILED - level stayed %d after applying preset 1."),
							AppliedLevel);
					}
					// Restore whatever the player had before the probe.
					if (OriginalLevel >= 0)
					{
						PC->ProbeApplyQuality(OriginalLevel);
					}
				}
			}
			else if (SettingsProbeStage == 3 && SettingsProbeElapsed >= 7.5f)
			{
				SettingsProbeStage = 4;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->OpenMainMenu();
					if (PC->IsMainMenuOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: main menu probe PASS - main menu opened."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: MAIN MENU PROBE FAILED - main menu did not open."));
					}
				}
			}
			else if (SettingsProbeStage == 4 && SettingsProbeElapsed >= 8.5f)
			{
				SettingsProbeStage = 5;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->CloseMainMenu();
					if (!PC->IsMainMenuOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: main menu probe PASS - main menu closed."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: MAIN MENU PROBE FAILED - main menu did not close."));
					}
				}
			}
		}

		// Inventory panel probe: open, then close, by dispatching a simulated I key tap to the
		// controller. That exercises the real input path (PlayerController::InputKey ->
		// BindKey(EKeys::I) -> ToggleInventory) rather than calling the controller API directly.
		// InputKey queues the event and PlayerInput processes it on the next input tick, so each
		// press is checked one stage later rather than synchronously (the first attempt checked
		// immediately and logged a false FAIL - the tap had opened the panel a tick later).
		if (InventoryProbeStage < 3)
		{
			InventoryProbeElapsed += DeltaSeconds;
			if (InventoryProbeStage == 0 && InventoryProbeElapsed >= 10.f)
			{
				InventoryProbeStage = 1;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Inventory), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Inventory), IE_Released, 0.f));
				}
			}
			else if (InventoryProbeStage == 1 && InventoryProbeElapsed >= 11.f)
			{
				InventoryProbeStage = 2;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (PC->IsInventoryPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: inventory probe PASS - inventory panel opened."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: INVENTORY PROBE FAILED - inventory panel did not open."));
					}
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Inventory), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Inventory), IE_Released, 0.f));
				}
			}
			else if (InventoryProbeStage == 2 && InventoryProbeElapsed >= 12.f)
			{
				InventoryProbeStage = 3;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (!PC->IsInventoryPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: inventory probe PASS - inventory panel closed."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: INVENTORY PROBE FAILED - inventory panel did not close."));
					}
				}
			}
		}

		// Map panel probe: open, then close, by dispatching a simulated M key tap to the
		// controller (InputKey -> BindKey(EKeys::M) -> ToggleMap), again checked on the next
		// input tick.
		if (MapProbeStage < 3)
		{
			MapProbeElapsed += DeltaSeconds;
			if (MapProbeStage == 0 && MapProbeElapsed >= 13.f)
			{
				MapProbeStage = 1;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Map), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Map), IE_Released, 0.f));
				}
			}
			else if (MapProbeStage == 1 && MapProbeElapsed >= 14.f)
			{
				MapProbeStage = 2;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (PC->IsMapPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: map probe PASS - map panel opened."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: MAP PROBE FAILED - map panel did not open."));
					}
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Map), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Map), IE_Released, 0.f));
				}
			}
			else if (MapProbeStage == 2 && MapProbeElapsed >= 15.f)
			{
				MapProbeStage = 3;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (!PC->IsMapPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: map probe PASS - map panel closed."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: MAP PROBE FAILED - map panel did not close."));
					}
				}
			}
		}

		// Crafting panel probe: a simulated C key tap through the real input path
		// (InputKey -> BindKey(EKeys::C) -> ToggleCrafting), checked on the next input tick.
		if (CraftProbeStage < 3)
		{
			CraftProbeElapsed += DeltaSeconds;
			if (CraftProbeStage == 0 && CraftProbeElapsed >= 16.f)
			{
				CraftProbeStage = 1;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Crafting), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Crafting), IE_Released, 0.f));
				}
			}
			else if (CraftProbeStage == 1 && CraftProbeElapsed >= 17.f)
			{
				CraftProbeStage = 2;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (PC->IsCraftingPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: crafting probe PASS - crafting panel opened."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: CRAFTING PROBE FAILED - crafting panel did not open."));
					}
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Crafting), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Crafting), IE_Released, 0.f));
				}
			}
			else if (CraftProbeStage == 2 && CraftProbeElapsed >= 18.f)
			{
				CraftProbeStage = 3;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (!PC->IsCraftingPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: crafting probe PASS - crafting panel closed."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: CRAFTING PROBE FAILED - crafting panel did not close."));
					}
				}
			}
		}

		// Social panel probe: simulated O key tap through the real input path
		// (InputKey -> BindKey(EKeys::O) -> ToggleSocial), checked on the next input tick.
		if (SocialProbeStage < 3)
		{
			SocialProbeElapsed += DeltaSeconds;
			if (SocialProbeStage == 0 && SocialProbeElapsed >= 19.f)
			{
				SocialProbeStage = 1;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Social), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Social), IE_Released, 0.f));
				}
			}
			else if (SocialProbeStage == 1 && SocialProbeElapsed >= 20.f)
			{
				SocialProbeStage = 2;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (PC->IsSocialPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: social probe PASS - social panel opened."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: SOCIAL PROBE FAILED - social panel did not open."));
					}
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Social), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Social), IE_Released, 0.f));
				}
			}
			else if (SocialProbeStage == 2 && SocialProbeElapsed >= 21.f)
			{
				SocialProbeStage = 3;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (!PC->IsSocialPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: social probe PASS - social panel closed."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: SOCIAL PROBE FAILED - social panel did not close."));
					}
				}
			}
		}
		// Character sheet probe: simulated K key tap through the real input path
		// (InputKey -> BindKey(EKeys::K) -> ToggleCharacterSheet), checked on the next input tick.
		if (CharSheetProbeStage < 3)
		{
			CharSheetProbeElapsed += DeltaSeconds;
			if (CharSheetProbeStage == 0 && CharSheetProbeElapsed >= 22.f)
			{
				CharSheetProbeStage = 1;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::CharacterSheet), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::CharacterSheet), IE_Released, 0.f));
				}
			}
			else if (CharSheetProbeStage == 1 && CharSheetProbeElapsed >= 23.f)
			{
				CharSheetProbeStage = 2;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (PC->IsCharacterSheetOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: character sheet probe PASS - character sheet opened."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: CHARACTER SHEET PROBE FAILED - character sheet did not open."));
					}
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::CharacterSheet), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::CharacterSheet), IE_Released, 0.f));
				}
			}
			else if (CharSheetProbeStage == 2 && CharSheetProbeElapsed >= 24.f)
			{
				CharSheetProbeStage = 3;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (!PC->IsCharacterSheetOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: character sheet probe PASS - character sheet closed."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: CHARACTER SHEET PROBE FAILED - character sheet did not close."));
					}
				}
			}
		}
		// Settlement / structures probe: simulated N key tap through the real input path
		// (InputKey -> BindKey(EKeys::N) -> ToggleSettlement), checked on the next input tick.
		if (SettlementProbeStage < 3)
		{
			SettlementProbeElapsed += DeltaSeconds;
			if (SettlementProbeStage == 0 && SettlementProbeElapsed >= 25.f)
			{
				SettlementProbeStage = 1;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Settlement), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Settlement), IE_Released, 0.f));
				}
			}
			else if (SettlementProbeStage == 1 && SettlementProbeElapsed >= 26.f)
			{
				SettlementProbeStage = 2;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (PC->IsSettlementPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: settlement probe PASS - settlement panel opened."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: SETTLEMENT PROBE FAILED - settlement panel did not open."));
					}
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Settlement), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Settlement), IE_Released, 0.f));
				}
			}
			else if (SettlementProbeStage == 2 && SettlementProbeElapsed >= 27.f)
			{
				SettlementProbeStage = 3;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (!PC->IsSettlementPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: settlement probe PASS - settlement panel closed."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: SETTLEMENT PROBE FAILED - settlement panel did not close."));
					}
				}
			}
		}
		// Accessibility probe: the settings' HUD-size option writes [LFAccessibility] HudScale and the
		// HUD widget applies it to its render transform; drive it 1.0 -> 1.3 -> 1.0 and read the
		// applied scale back from the live HUD widget.
		if (HudScaleProbeStage < 3)
		{
			HudScaleProbeElapsed += DeltaSeconds;
			ULFGameHUDWidget* HudWidget = nullptr;
			if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
			{
				if (ALFLandingHUD* Hud = Cast<ALFLandingHUD>(PC->GetHUD()))
				{
					HudWidget = Hud->GetHUDWidget();
				}
			}
			if (HudScaleProbeStage == 0 && HudScaleProbeElapsed >= 28.f)
			{
				HudScaleProbeStage = 1;
				ULFGameHUDWidget::SetHudScale(1.3f);
				if (HudWidget) { HudWidget->ApplyHudScaleNow(); }
			}
			else if (HudScaleProbeStage == 1 && HudScaleProbeElapsed >= 29.f)
			{
				HudScaleProbeStage = 2;
				if (!HudWidget)
				{
					UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: HUD SCALE PROBE FAILED - no live HUD widget."));
				}
				else if (FMath::IsNearlyEqual(HudWidget->GetAppliedHudScale(), 1.3f, 0.01f))
				{
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: hud scale probe PASS - large HUD applied (render scale %.2f)."), HudWidget->GetAppliedHudScale());
				}
				else
				{
					UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: HUD SCALE PROBE FAILED - large HUD not applied (render scale %.2f)."), HudWidget->GetAppliedHudScale());
				}
				ULFGameHUDWidget::SetHudScale(1.0f);
				if (HudWidget) { HudWidget->ApplyHudScaleNow(); }
			}
			else if (HudScaleProbeStage == 2 && HudScaleProbeElapsed >= 30.f)
			{
				HudScaleProbeStage = 3;
				if (HudWidget && FMath::IsNearlyEqual(HudWidget->GetAppliedHudScale(), 1.0f, 0.01f))
				{
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: hud scale probe PASS - HUD size restored (render scale %.2f)."), HudWidget->GetAppliedHudScale());
				}
				else
				{
					UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: HUD SCALE PROBE FAILED - HUD size not restored."));
				}
			}
		}
		// Mission-log panel probe: simulated L key tap through the real input path
		// (InputKey -> BindKey(EKeys::L) -> ToggleMission), checked on the next input tick.
		if (MissionProbeStage < 3)
		{
			MissionProbeElapsed += DeltaSeconds;
			if (MissionProbeStage == 0 && MissionProbeElapsed >= 31.f)
			{
				MissionProbeStage = 1;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Mission), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Mission), IE_Released, 0.f));
				}
			}
			else if (MissionProbeStage == 1 && MissionProbeElapsed >= 32.f)
			{
				MissionProbeStage = 2;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (PC->IsMissionPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: mission probe PASS - mission panel opened."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: MISSION PROBE FAILED - mission panel did not open."));
					}
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Mission), IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(FLFClientSettings::GetPanelKey(ELFPanelShortcut::Mission), IE_Released, 0.f));
				}
			}
			else if (MissionProbeStage == 2 && MissionProbeElapsed >= 33.f)
			{
				MissionProbeStage = 3;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (!PC->IsMissionPanelOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: mission probe PASS - mission panel closed."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: MISSION PROBE FAILED - mission panel did not close."));
					}
				}
			}
		}
		// HUD controls overlay probe (T-246): a simulated F1 key tap through the real input path
		// (InputKey -> BindKey(EKeys::F1) -> ToggleHudHelp -> ULFGameHUDWidget::ToggleControlsHelp),
		// open then closed check. Runs in the free slot 34-36 s, before the guild probe.
		if (HudHelpProbeStage < 3)
		{
			HudHelpProbeElapsed += DeltaSeconds;
			if (HudHelpProbeStage == 0 && HudHelpProbeElapsed >= 34.f)
			{
				HudHelpProbeStage = 1;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F1, IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F1, IE_Released, 0.f));
				}
			}
			else if (HudHelpProbeStage == 1 && HudHelpProbeElapsed >= 35.f)
			{
				HudHelpProbeStage = 2;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (PC->IsHudHelpOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: hud help probe PASS - controls overlay opened."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: HUD HELP PROBE FAILED - controls overlay did not open."));
					}
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F1, IE_Pressed, 1.f));
					PC->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::F1, IE_Released, 0.f));
				}
			}
			else if (HudHelpProbeStage == 2 && HudHelpProbeElapsed >= 35.8f)
			{
				HudHelpProbeStage = 3;
				if (ALFPlayerController* PC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
				{
					if (!PC->IsHudHelpOpen())
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: hud help probe PASS - controls overlay closed."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: HUD HELP PROBE FAILED - controls overlay did not close."));
					}
				}
			}
		}
		// Frontier Guilds probe (T-233): opens the real panel with G and drives its own Create and
		// Leave buttons against the backend from a REMOTE client. This is the path that uses the
		// server-side identity patch (the client never knows its character id) and the
		// ClientBackendReply inbox; it runs after every panel probe (33 s) and finishes by ~50 s (T-239: the leave wait was 2.5 s and flaked at 3.0 s under load, now 5 s).
		if (GuildProbeStage < 6)
		{
			GuildProbeElapsed += DeltaSeconds;
			ALFPlayerController* GuildPC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
			ULFGuildWidget* GuildWidget = GuildPC ? GuildPC->GetGuildWidget() : nullptr;
			if (GuildWidget)
			{
				// UMG widgets do not tick under -nullrhi (KI-031-era finding: the headless harness
				// never ticks UMG), so the probe pumps the backend reply inbox itself.
				GuildWidget->ProbePumpReplies();
			}
			if (GuildProbeStage == 0 && GuildProbeElapsed >= 36.f)
			{
				GuildProbeStage = 1;
				// 5-char tag [A-Z0-9]: "Q" + 4 hex digits, unique per probe run.
				GuildProbeTag = FString::Printf(TEXT("Q%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(4).ToUpper());
				if (GuildPC)
				{
					GuildPC->ToggleGuild();
				}
			}
			else if (GuildProbeStage == 1 && GuildProbeElapsed >= 38.5f)
			{
				GuildProbeStage = 2;
				if (GuildPC && GuildPC->IsGuildPanelOpen() && GuildWidget)
				{
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: guild probe PASS - guild panel opened (G)."));
					// Clear any guild left over from an aborted earlier run before creating one.
					GuildWidget->ProbeRunAction(TEXT("leave"), FString(), FString());
				}
				else
				{
					UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: GUILD PROBE FAILED - guild panel did not open."));
					GuildProbeStage = 6;
				}
			}
			else if (GuildProbeStage == 2 && GuildProbeElapsed >= 41.f)
			{
				GuildProbeStage = 3;
				if (GuildWidget)
				{
					GuildWidget->ProbeRunAction(TEXT("create"), TEXT("Probe Guild"), GuildProbeTag);
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: guild probe: create requested (tag %s)."), *GuildProbeTag);
				}
			}
			else if (GuildProbeStage == 3 && GuildProbeElapsed >= 43.5f)
			{
				GuildProbeStage = 4;
				if (GuildWidget)
				{
					const FString Status = GuildWidget->ProbeGetStatus();
					const FString MyGuild = GuildWidget->ProbeGetMyGuildText();
					const bool bCreated = Status.Contains(TEXT("Guild created")) && MyGuild.Contains(FString::Printf(TEXT("[%s]"), *GuildProbeTag));
					if (bCreated)
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: guild probe PASS - create round trip (status '%s')."), *Status);
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: GUILD PROBE FAILED - create round trip (status '%s' my guild '%s')."), *Status, *MyGuild.Left(80));
					}
					if (Status.Contains(TEXT("Guild created")))
					{
						// Always clean up a guild this probe created, pass or fail.
						GuildWidget->ProbeRunAction(TEXT("leave"), FString(), FString());
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: guild probe: leave requested."));
					}
					else
					{
						GuildProbeStage = 6;
					}
				}
			}
			else if (GuildProbeStage == 4 && GuildProbeElapsed >= 48.5f)
			{
				GuildProbeStage = 5;
				if (GuildWidget)
				{
					const FString Status = GuildWidget->ProbeGetStatus();
					const FString MyGuild = GuildWidget->ProbeGetMyGuildText();
					if (Status.Contains(TEXT("left the guild")) && MyGuild.Contains(TEXT("Not in a guild")))
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: guild probe PASS - leave round trip (status '%s')."), *Status);
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: GUILD PROBE FAILED - leave round trip (status '%s' my guild '%s')."), *Status, *MyGuild.Left(80));
					}
				}
			}
			else if (GuildProbeStage == 5 && GuildProbeElapsed >= 49.5f)
			{
				GuildProbeStage = 6;
				if (GuildPC && GuildPC->IsGuildPanelOpen())
				{
					GuildPC->ToggleGuild();
				}
				UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: guild probe complete."));
			}
		}
		// Frontier Exchange probe (T-236): opens the real market panel with P on a remote client,
		// checks the browse read round trip, and when the character carries a Ferrite Shard lists
		// one for a high price, checks MY LISTINGS, cancels it and checks the refund. Runs after
		// the guild probe (which closes its panel at 49.5 s) and finishes by 60 s.
		if (MarketProbeStage < 7)
		{
			MarketProbeElapsed += DeltaSeconds;
			ALFPlayerController* MarketPC = Cast<ALFPlayerController>(UGameplayStatics::GetPlayerController(this, 0));
			ULFMarketWidget* MarketWidget = MarketPC ? MarketPC->GetMarketWidget() : nullptr;
			if (MarketWidget)
			{
				// UMG widgets do not tick under -nullrhi: pump replies + wallet by hand.
				MarketWidget->ProbePumpReplies();
			}
			if (MarketProbeStage == 0 && MarketProbeElapsed >= 51.5f)
			{
				MarketProbeStage = 1;
				if (MarketPC)
				{
					MarketPC->ToggleMarket();
				}
			}
			else if (MarketProbeStage == 1 && MarketProbeElapsed >= 54.f)
			{
				if (MarketPC && MarketPC->IsMarketPanelOpen() && MarketWidget)
				{
					UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: market probe PASS - market panel opened (P)."));
					const FString Browse = MarketWidget->ProbeGetBrowseText();
					const bool bBrowseOk = !Browse.IsEmpty() && !Browse.Contains(TEXT("unavailable"));
					if (bBrowseOk)
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: market probe PASS - browse read round trip ('%s')."), *Browse.Left(90).Replace(TEXT("\n"), TEXT(" | ")));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: MARKET PROBE FAILED - browse read ('%s')."), *Browse.Left(90));
					}
					const FString Wallet = MarketWidget->ProbeGetWalletText();
					const int32 Shards = ULFMarketWidget::ParseWalletCount(Wallet, TEXT("Ferrite Shard"));
					if (bBrowseOk && Shards >= 1)
					{
						MarketProbeStage = 2;
						MarketWidget->ProbeRunAction(TEXT("list"), TEXT("FerriteShard"), TEXT("1"), TEXT("999999"));
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: market probe: list requested (FerriteShard x1 @ 999999, carried %d)."), Shards);
					}
					else
					{
						MarketProbeStage = 6;
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: market probe SKIPPED - list/cancel (carried Ferrite Shard %d, browse ok %d)."), Shards, bBrowseOk ? 1 : 0);
					}
				}
				else
				{
					UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: MARKET PROBE FAILED - market panel did not open."));
					MarketProbeStage = 7;
				}
			}
			else if (MarketProbeStage == 2 && MarketProbeElapsed >= 56.5f)
			{
				MarketProbeStage = 3;
				if (MarketWidget)
				{
					const FString Status = MarketWidget->ProbeGetStatus();
					const FString Mine = MarketWidget->ProbeGetMyListingsText();
					if (Status.Contains(TEXT("Listed")) && Mine.Contains(TEXT("[open]")) && Mine.Contains(TEXT("FerriteShard x1")))
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: market probe PASS - list round trip (status '%s')."), *Status);
						MarketWidget->ProbeRunAction(TEXT("cancel"), TEXT("1"), FString(), FString());
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: market probe: cancel requested."));
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: MARKET PROBE FAILED - list round trip (status '%s' mine '%s')."), *Status, *Mine.Left(80));
						MarketProbeStage = 6;
					}
				}
			}
			else if (MarketProbeStage == 3 && MarketProbeElapsed >= 59.f)
			{
				MarketProbeStage = 6;
				if (MarketWidget)
				{
					const FString Status = MarketWidget->ProbeGetStatus();
					if (Status.Contains(TEXT("Listing cancelled")))
					{
						UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: market probe PASS - cancel round trip (status '%s')."), *Status);
					}
					else
					{
						UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest CLIENT: MARKET PROBE FAILED - cancel round trip (status '%s')."), *Status);
					}
				}
			}
			else if (MarketProbeStage == 6 && MarketProbeElapsed >= 60.f)
			{
				MarketProbeStage = 7;
				if (MarketPC && MarketPC->IsMarketPanelOpen())
				{
					MarketPC->ToggleMarket();
				}
				UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: market probe complete."));
			}
		}
		TickAccumulator += DeltaSeconds;
		if (TickAccumulator >= 1.f)
		{
			TickAccumulator -= 1.f;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest CLIENT: replicated server tick %d, harvests %d, authority checks %d pass / %d fail, rpc probe %d pass / %d fail (local net mode %d)"),
				ServerTicks, ServerHarvests, AuthorityChecksPassed, AuthorityChecksFailed,
				RpcProbePassed, RpcProbeFailed, static_cast<int32>(World->GetNetMode()));
		}
		return;
	}

	TickAccumulator += DeltaSeconds;
	if (TickAccumulator >= 1.f)
	{
		TickAccumulator -= 1.f;
		++ServerTicks;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: tick %d (harvests %d)"), ServerTicks, ServerHarvests);
	}

	// Keep the probe pawn pointed at its node for the whole probe window (KI-008).
	KeepProbeAimed();
	KeepDemolishProbeAimed();
	// Settle each probe on the tick its effect is observed; the timers below are only the
	// failure deadline for a client that never got its shots through (KI-027: under load the
	// deadline could expire before a slow client's shots and their RPCs had arrived).
	CheckRpcProbeHarvest();
	CheckDemolishProbeRemoval();
}

void ALFAutoTestReporter::LogPerformanceSummary()
{
	if (PerfFrameSamplesMs.Num() == 0)
	{
		return;
	}

	TArray<float> Sorted = PerfFrameSamplesMs;
	Sorted.Sort();
	const int32 N = Sorted.Num();
	double Sum = 0.0;
	for (const float Ms : Sorted)
	{
		Sum += Ms;
	}
	const float Avg = static_cast<float>(Sum / N);
	const float P50 = Sorted[N / 2];
	const float P95 = Sorted[FMath::Clamp(FMath::CeilToInt(0.95f * N) - 1, 0, N - 1)];
	const float Max = Sorted.Last();

	// Count over-budget frames: 33.3 ms is one 30 Hz server tick and 16.7 ms is a 60 fps frame.
	// These two counters separate "a few real hitches" from "a uniformly slow window", which an
	// average cannot tell apart.
	int32 Over33 = 0;
	int32 Over16 = 0;
	for (const float Ms : Sorted)
	{
		if (Ms > 33.3f) { ++Over33; }
		if (Ms > 16.7f) { ++Over16; }
	}

	// The window's own statistics, then reset: this is a rolling 10-second window, not a
	// cumulative average. Cumulative stats were dominated by the first frame after map load
	// (clamped at 400 ms), hiding whether later windows were actually smooth.
	UE_LOG(LogLFGameplay, Log,
		TEXT("LFAutoTest %s PERF window (%s): frames %d over %.1fs | avg %.2f ms (%.1f fps) | p50 %.2f | p95 %.2f | max %.2f | over33ms %d | over16ms %d"),
		HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"),
		GUsingNullRHI ? TEXT("simulation only, -nullrhi") : TEXT("real renderer, frame time incl. GPU"),
		N, PerfElapsedSeconds,
		Avg, Avg > 0.f ? 1000.f / Avg : 0.f,
		P50, P95, Max, Over33, Over16);

	PerfFrameSamplesMs.Reset();
	PerfElapsedSeconds = 0.f;
}

void ALFAutoTestReporter::RecordServerHarvest()
{
	if (!HasAuthority())
	{
		return;
	}
	++ServerHarvests;
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authoritative harvest recorded (%d)"), ServerHarvests);
}

void ALFAutoTestReporter::RunAuthoritySelfCheck()
{
	if (!HasAuthority())
	{
		return;
	}

	// Repeat until a real player pawn exists: on a listen server with no controller there is
	// nothing to drive, and a check that never ran must never be reported as a pass.
	ALivingFrontierCharacter* Pawn = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			Pawn = Cast<ALivingFrontierCharacter>(PC->GetPawn());
			if (Pawn)
			{
				break;
			}
		}
	}

	if (!Pawn)
	{
		if (++SelfCheckAttempts < 60)
		{
			GetWorldTimerManager().SetTimer(SelfCheckTimer, this, &ALFAutoTestReporter::RunAuthoritySelfCheck, 2.f, false);
			return;
		}
		UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: authority self-check skipped - no player pawn after %d attempts."), SelfCheckAttempts);
		return;
	}

	ALFResourceNode* Node = nullptr;
	for (TActorIterator<ALFResourceNode> It(GetWorld()); It; ++It)
	{
		if (It->GetActorLocation().Z > -1000.f)
		{
			Node = *It;
			break;
		}
	}
	if (!Node)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: authority self-check skipped - no resource node in world."));
		return;
	}

	const int32 PackedBefore = Pawn->GetResourceCount(Node->ResourceId);

	// Check 1 (must fail): the server rejects an out-of-range interaction even though the client
	// never gets to choose the actor - this is the difficulty gate, not a trust-the-client path.
	Pawn->SetActorLocation(Node->GetActorLocation() + FVector(100000.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	const bool bFarHarvest = Pawn->TryInteractWith(Node);
	const int32 PackedAfterFar = Pawn->GetResourceCount(Node->ResourceId);
	if (bFarHarvest || PackedAfterFar != PackedBefore)
	{
		++AuthorityChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 1 FAILED - out-of-range harvest was accepted (delta %d)."), PackedAfterFar - PackedBefore);
	}
	else
	{
		++AuthorityChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 1 pass - out-of-range harvest rejected."));
	}

	// Check 2 (must succeed): in range, the same production gate accepts the harvest and only the
	// server's inventory changes.
	Pawn->SetActorLocation(Node->GetActorLocation() + FVector(0.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
	const bool bNearHarvest = Pawn->TryInteractWith(Node);
	const int32 PackedAfterNear = Pawn->GetResourceCount(Node->ResourceId);
	if (!bNearHarvest || PackedAfterNear <= PackedAfterFar)
	{
		++AuthorityChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 2 FAILED - in-range harvest rejected (held %d, was %d)."), PackedAfterNear, PackedAfterFar);
	}
	else
	{
		++AuthorityChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 2 pass - in-range harvest accepted, inventory %d -> %d."), PackedAfterFar, PackedAfterNear);
	}

	// Check 3 (client-side authority) is not run here on purpose: on a server a direct
	// AddResource *must* succeed, because that is what authority means. Writing inventory
	// directly proves nothing server-side; the meaningful test is that a client cannot, which
	// runs in the !HasAuthority() branch of Tick() and reports "authority check 3" there.

	// Check 4: damage reduces health by the amount the server applied.
	const int32 HealthBefore = Pawn->GetHealth();
	Pawn->TakeDamage(10.f, FDamageEvent(), nullptr, this);
	const int32 HealthAfter = Pawn->GetHealth();
	if (HealthAfter == HealthBefore - 10)
	{
		++AuthorityChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 4 pass - damage reduced health %d -> %d."), HealthBefore, HealthAfter);
	}
	else
	{
		++AuthorityChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 4 FAILED - damage did not reduce health (%d -> %d)."), HealthBefore, HealthAfter);
	}

	// Check 5: lethal damage respawns at full health (death + respawn path).
	Pawn->TakeDamage(1000.f, FDamageEvent(), nullptr, this);
	if (Pawn->GetHealth() == Pawn->GetMaxHealth())
	{
		++AuthorityChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 5 pass - lethal damage respawned pawn at %d/%d health."), Pawn->GetHealth(), Pawn->GetMaxHealth());
	}
	else
	{
		++AuthorityChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 5 FAILED - lethal damage left health at %d/%d."), Pawn->GetHealth(), Pawn->GetMaxHealth());
	}

	// Checks 6 and 7 cover the build verb. They run through the production entry point
	// (TryBuildAt), not by spawning an actor directly, so what is proven is the same path a
	// player's BuildStructure() takes after the ServerBuild RPC arrives.
	const ALFStructure* StructureDefaults = GetDefault<ALFStructure>();

	// Check 6 (must fail): with the cost withheld, no structure is created and nothing is charged.
	if (StructureDefaults)
	{
		const int32 HeldBefore = Pawn->GetResourceCount(StructureDefaults->CostResourceId);
		// Drain the cost resource so affordability is unambiguous regardless of what was gathered.
		Pawn->RemoveResource(StructureDefaults->CostResourceId, HeldBefore);
		const FVector Site = Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 100.f;
		const int32 BuiltBefore = Pawn->GetStructuresBuilt();
		AActor* Refused = Pawn->TryBuildAt(Site);
		if (Refused == nullptr && Pawn->GetStructuresBuilt() == BuiltBefore)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 6 pass - build refused with no resources held."));
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 6 FAILED - build succeeded with 0 %s held."), *StructureDefaults->CostResourceId.ToString());
		}

		// Check 7 (must succeed): grant exactly the cost, build, and confirm the charge landed.
		Pawn->AddResource(StructureDefaults->CostResourceId, StructureDefaults->CostAmount);
		const int32 BuiltBeforeOk = Pawn->GetStructuresBuilt();
		AActor* Built = Pawn->TryBuildAt(Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 100.f);
		const int32 HeldAfter = Pawn->GetResourceCount(StructureDefaults->CostResourceId);
		if (Built != nullptr && Pawn->GetStructuresBuilt() == BuiltBeforeOk + 1 && HeldAfter == 0)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 7 pass - build succeeded, %d %s charged, structure '%s' spawned."),
				StructureDefaults->CostAmount, *StructureDefaults->CostResourceId.ToString(), *Built->GetName());
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 7 FAILED - build with exact cost did not complete (built=%d, held %d -> %d)."),
				Built != nullptr ? 1 : 0, StructureDefaults->CostAmount, HeldAfter);
		}

		// Check 8: settlement ownership blocks a second builder (anti-griefing).
		//
		// Check 7 founded a settlement, so the ground around that structure now belongs to the
		// host pawn. The rule under test is that a *different* builder is refused there while the
		// founder is still allowed. Testing the registry directly is deliberate: it isolates the
		// permission decision from affordability, so a failure here cannot be explained away as
		// the intruder simply being poor.
		if (ALFSettlementRegistry* Registry = ALFSettlementRegistry::GetOrCreate(GetWorld()))
		{
			const FVector Claimed = Built ? Built->GetActorLocation()
				: Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 100.f;
			const FString Founder = Registry->GetFounderAt(Claimed);
			const FString OwnerId = Registry->GetOwnerIdAt(Claimed);

			FString IgnoredId;
			const bool bFounderAllowed = !OwnerId.IsEmpty() && Registry->CanBuildAt(Claimed, OwnerId, IgnoredId);
			// A different owner id must be refused. "char_intruder" is deliberately a valid-looking
			// id rather than an empty string, so this proves the owner comparison and not merely
			// the empty-id guard.
			const bool bIntruderAllowed = Registry->CanBuildAt(Claimed, TEXT("char_intruder"), IgnoredId);
			// KI-026 regression guard: an empty id must never be treated as the owner.
			const bool bEmptyIdAllowed = Registry->CanBuildAt(Claimed, FString(), IgnoredId);

			if (!OwnerId.IsEmpty() && bFounderAllowed && !bIntruderAllowed && !bEmptyIdAllowed)
			{
				++AuthorityChecksPassed;
				UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 8 pass - settlement '%s' owned by '%s' (%s); founder may build, an intruder and an empty id are refused."),
					*IgnoredId, *Founder, *OwnerId);
			}
			else
			{
				++AuthorityChecksFailed;
				UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 8 FAILED - settlement permission wrong (owner '%s' id '%s': founder allowed=%d, intruder allowed=%d, empty-id allowed=%d, settlements=%d)."),
					*Founder, *OwnerId, bFounderAllowed ? 1 : 0, bIntruderAllowed ? 1 : 0, bEmptyIdAllowed ? 1 : 0, Registry->GetSettlementCount());
			}
		}
	}

	// Check 9: progression reward - each level gained raises the maximum health by 10.
	{
		const int32 LevelBefore = Pawn->GetProgressionLevel();
		const int32 MaxBefore = Pawn->GetMaxHealth();
		const int32 XpNeeded = Pawn->GetXpToNextLevel();
		const int32 Check9HealthBefore = Pawn->GetHealth();
		if (XpNeeded > 0)
		{
			Pawn->AwardXp(XpNeeded);
			const int32 LevelAfter = Pawn->GetProgressionLevel();
			const int32 MaxAfter = Pawn->GetMaxHealth();
			const int32 Check9HealthAfter = Pawn->GetHealth();
			const int32 ExpectedAfter = FMath::Min(MaxAfter, Check9HealthBefore + 10 * (LevelAfter - LevelBefore));
			if (LevelAfter > LevelBefore && MaxAfter == MaxBefore + 10 * (LevelAfter - LevelBefore) && Check9HealthAfter == ExpectedAfter)
			{
				++AuthorityChecksPassed;
				UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 9 pass - level %d -> %d raised max health %d -> %d and healed %d -> %d."),
					LevelBefore, LevelAfter, MaxBefore, MaxAfter, Check9HealthBefore, Check9HealthAfter);
			}
			else
			{
				++AuthorityChecksFailed;
				UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 9 FAILED - level %d -> %d, max health %d -> %d."),
					LevelBefore, LevelAfter, MaxBefore, MaxAfter);
			}
		}
	}

	// Check 11: build range gate - a site far from the pawn is refused before any cost is spent.
	{
		const int32 BuiltBeforeFar = Pawn->GetStructuresBuilt();
		const int32 FerriteBeforeFar = Pawn->GetResourceCount(TEXT("FerriteShard"));
		AActor* FarBuilt = Pawn->TryBuildAt(Pawn->GetActorLocation() + FVector(6000.f, 0.f, 0.f));
		if (FarBuilt == nullptr && Pawn->GetStructuresBuilt() == BuiltBeforeFar && Pawn->GetResourceCount(TEXT("FerriteShard")) == FerriteBeforeFar)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 11 pass - out-of-range build refused, nothing spent (built %d, ferrite %d)."), Pawn->GetStructuresBuilt(), Pawn->GetResourceCount(TEXT("FerriteShard")));
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 11 FAILED - out-of-range build was not refused (built %d, ferrite %d)."), Pawn->GetStructuresBuilt(), Pawn->GetResourceCount(TEXT("FerriteShard")));
		}
	}

	// Check 12: Field Medkit - consuming one heals 40 (capped at max) and removes the stack.
	{
		const int32 MedkitHealthBefore = Pawn->GetHealth();
		const int32 MedkitDamage = FMath::Clamp(MedkitHealthBefore - 1, 1, 30);
		// Damage and use happen synchronously in this one frame, so a predator cannot interleave
		// (SetCanBeDamaged must NOT be turned off before TakeDamage - it would refuse the damage).
		Pawn->TakeDamage(static_cast<float>(MedkitDamage), FDamageEvent(), nullptr, Pawn);
		const int32 MedkitHealthDamaged = Pawn->GetHealth();
		const int32 MedkitsBeforeMedkitCheck = Pawn->GetResourceCount(TEXT("Medkit"));
		Pawn->AddResource(TEXT("Medkit"), 1);
		const bool bMedkitUsed = Pawn->TryUseMedkit();
		const int32 MedkitHealthAfter = Pawn->GetHealth();
		const int32 MedkitCountAfter = Pawn->GetResourceCount(TEXT("Medkit"));
		// Compare against the count before the check: an earlier run may have persisted a Medkit stack.
		if (bMedkitUsed && MedkitHealthAfter == FMath::Min(Pawn->GetMaxHealth(), MedkitHealthDamaged + 40)
			&& MedkitHealthAfter > MedkitHealthDamaged && MedkitCountAfter == MedkitsBeforeMedkitCheck)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 12 pass - Field Medkit healed %d -> %d and consumed the item (medkits left %d)."),
				MedkitHealthDamaged, MedkitHealthAfter, MedkitCountAfter);
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 12 FAILED - Field Medkit healed %d -> %d, used=%d, medkits left %d."),
				MedkitHealthDamaged, MedkitHealthAfter, bMedkitUsed ? 1 : 0, MedkitCountAfter);
		}
	}

	// Check 13: typed build - a beacon is a different structure type with its own price, and the
	// type survives on the actor rather than being inferred by the caller. Demolishing it refunds
	// half of the BEACON price, which is what proves the per-type cost reached the transaction.
	{
		const int32 BeaconBuiltBefore = Pawn->GetStructuresBuilt();
		const int32 BeaconFerriteBefore = Pawn->GetResourceCount(TEXT("FerriteShard"));
		const int32 BeaconCost = ALFStructure::GetCostForType(ELFStructureType::Beacon);
		Pawn->AddResource(TEXT("FerriteShard"), BeaconCost);
		const int32 BeaconFerriteFunded = Pawn->GetResourceCount(TEXT("FerriteShard"));

		ALFStructure* Beacon = Cast<ALFStructure>(Pawn->TryBuildAtType(Pawn->FindBuildSite(), ELFStructureType::Beacon));
		const int32 BeaconFerriteAfter = Pawn->GetResourceCount(TEXT("FerriteShard"));
		const bool bBeaconTyped = Beacon && Beacon->GetStructureType() == ELFStructureType::Beacon;
		const bool bBeaconCharged = BeaconFerriteAfter == BeaconFerriteFunded - BeaconCost;
		const bool bBeaconCounted = Pawn->GetStructuresBuilt() == BeaconBuiltBefore + 1;

		const bool bBeaconDemolished = Beacon && Pawn->TryDemolishTarget(Beacon);
		const int32 BeaconFerriteRefunded = Pawn->GetResourceCount(TEXT("FerriteShard"));

		// Demolition returns HALF the price in the same resource it charged, so a beacon refunds 2
		// ferrite where a habitat would refund 4. Reading that number is what proves the per-type
		// cost reached the transaction rather than the class default being charged.
		const bool bBeaconRefunded = bBeaconDemolished
			&& BeaconFerriteRefunded == BeaconFerriteAfter + BeaconCost / 2;
		// Restore the wallet so the later persistence checks see the balance they expect: the build
		// spent real ferrite and the half refund deliberately does not return all of it.
		if (BeaconFerriteRefunded > BeaconFerriteBefore)
		{
			Pawn->RemoveResource(TEXT("FerriteShard"), BeaconFerriteRefunded - BeaconFerriteBefore);
		}
		else if (BeaconFerriteRefunded < BeaconFerriteBefore)
		{
			Pawn->AddResource(TEXT("FerriteShard"), BeaconFerriteBefore - BeaconFerriteRefunded);
		}

		if (bBeaconTyped && bBeaconCharged && bBeaconCounted && bBeaconRefunded)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 13 pass - beacon built as type %d for %d ferrite, demolished for a %d ferrite refund."),
				static_cast<int32>(ELFStructureType::Beacon), BeaconCost, BeaconCost / 2);
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 13 FAILED - typed=%d charged=%d counted=%d refunded=%d (ferrite %d -> %d -> %d, cost %d)."),
				bBeaconTyped ? 1 : 0, bBeaconCharged ? 1 : 0, bBeaconCounted ? 1 : 0, bBeaconRefunded ? 1 : 0,
				BeaconFerriteFunded, BeaconFerriteAfter, BeaconFerriteRefunded, BeaconCost);
		}
	}

	// Check 14: Aether Beacon respawn anchor - dying while owning a standing beacon respawns the
	// pawn beside it instead of at the basin spawn. The pawn is teleported far away first, so
	// "near the beacon" cannot pass by accident from where it built the beacon.
	{
		const int32 RespawnFerriteBefore = Pawn->GetResourceCount(TEXT("FerriteShard"));
		Pawn->AddResource(TEXT("FerriteShard"), ALFStructure::GetCostForType(ELFStructureType::Beacon));
		ALFStructure* Anchor = Cast<ALFStructure>(Pawn->TryBuildAtType(Pawn->FindBuildSite(), ELFStructureType::Beacon));
		const bool bAnchorBuilt = Anchor && Anchor->IsConstructionComplete()
			&& Anchor->GetStructureType() == ELFStructureType::Beacon;
		const FVector AnchorLocation = Anchor ? Anchor->GetActorLocation() : FVector::ZeroVector;

		const FVector FarSpot(5000.f, 5000.f, 400.f);
		Pawn->SetActorLocation(FarSpot, false, nullptr, ETeleportType::TeleportPhysics);
		Pawn->TakeDamage(100000.f, FDamageEvent(), nullptr, Pawn);
		const FVector RespawnedAt = Pawn->GetActorLocation();
		const float DistToAnchor = FVector::Dist2D(RespawnedAt, AnchorLocation);
		const bool bNearAnchor = bAnchorBuilt && DistToAnchor < 500.f;
		const bool bLeftDeathSpot = FVector::Dist2D(RespawnedAt, FarSpot) > 1000.f;
		const bool bFullHealthAgain = Pawn->GetHealth() == Pawn->GetMaxHealth();

		// Demolish through the production gate (the pawn now stands within reach of the beacon).
		const bool bAnchorRemoved = Anchor && Pawn->TryDemolishTarget(Anchor);

		// Put the wallet back where the check found it: the beacon spent real ferrite and the
		// demolition refunds only half, and the later persistence checks expect a stable balance.
		const int32 RespawnFerriteAfter = Pawn->GetResourceCount(TEXT("FerriteShard"));
		if (RespawnFerriteAfter > RespawnFerriteBefore)
		{
			Pawn->RemoveResource(TEXT("FerriteShard"), RespawnFerriteAfter - RespawnFerriteBefore);
		}
		else if (RespawnFerriteAfter < RespawnFerriteBefore)
		{
			Pawn->AddResource(TEXT("FerriteShard"), RespawnFerriteBefore - RespawnFerriteAfter);
		}

		if (bAnchorBuilt && bNearAnchor && bLeftDeathSpot && bFullHealthAgain && bAnchorRemoved)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 14 pass - respawned %.0f cm from the Aether Beacon instead of the far death spot (health %d)."),
				DistToAnchor, Pawn->GetHealth());
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 14 FAILED - built=%d nearBeacon=%d (dist %.0f) leftDeathSpot=%d healthFull=%d anchorRemoved=%d."),
				bAnchorBuilt ? 1 : 0, bNearAnchor ? 1 : 0, DistToAnchor, bLeftDeathSpot ? 1 : 0,
				bFullHealthAgain ? 1 : 0, bAnchorRemoved ? 1 : 0);
		}
	}

	// Check 15: persisted type inference - a structure restored from a saved id comes back as the
	// right type. Two throwaway actors are spawned far above the basin and passed through the
	// production RestoreOwnership path with the ids the world document stores (a beacon id carries
	// the structb_ prefix, a habitat id struct_). Nothing is registered with the settlement
	// registry and both actors are destroyed in the same frame, so no world state is left behind.
	{
		FActorSpawnParameters RestoreParams;
		RestoreParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FVector RestoreSite = Pawn->GetActorLocation() + FVector(0.f, 0.f, 5000.f);
		ALFStructure* RestoredBeacon = GetWorld()->SpawnActor<ALFStructure>(
			ALFStructure::StaticClass(), RestoreSite, FRotator::ZeroRotator, RestoreParams);
		ALFStructure* RestoredHabitat = GetWorld()->SpawnActor<ALFStructure>(
			ALFStructure::StaticClass(), RestoreSite + FVector(300.f, 0.f, 0.f), FRotator::ZeroRotator, RestoreParams);
		bool bRestoreTyped = false;
		if (RestoredBeacon && RestoredHabitat)
		{
			RestoredBeacon->RestoreOwnership(TEXT("char_restore_probe"), TEXT("Restore Probe"), TEXT("structb_123_456_789"));
			RestoredHabitat->RestoreOwnership(TEXT("char_restore_probe"), TEXT("Restore Probe"), TEXT("struct_123_456_789"));
			bRestoreTyped = RestoredBeacon->IsConstructionComplete()
				&& RestoredBeacon->GetStructureType() == ELFStructureType::Beacon
				&& RestoredBeacon->CostAmount == ALFStructure::GetCostForType(ELFStructureType::Beacon)
				&& RestoredBeacon->GetOwnerCharacterName() == TEXT("Restore Probe")
				&& RestoredHabitat->IsConstructionComplete()
				&& RestoredHabitat->GetStructureType() == ELFStructureType::Habitat
				&& RestoredHabitat->CostAmount == ALFStructure::GetCostForType(ELFStructureType::Habitat);
		}
		if (RestoredBeacon)
		{
			RestoredBeacon->Destroy();
		}
		if (RestoredHabitat)
		{
			RestoredHabitat->Destroy();
		}
		if (bRestoreTyped)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 15 pass - restored ids infer the right structure type (structb_ -> Beacon, cost %d; struct_ -> Habitat, cost %d)."),
				ALFStructure::GetCostForType(ELFStructureType::Beacon), ALFStructure::GetCostForType(ELFStructureType::Habitat));
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 15 FAILED - restored structure type inference is wrong."));
		}
	}

	// Check 16: Frontier Supply Terminal - the currency sink. Interacting with the terminal
	// spends MedkitPrice credits and adds one Field Medkit. The pawn is teleported beside the
	// terminal for the interaction and every change is undone afterwards (wallet, medkit, position).
	{
		ALFVendorTerminal* Vendor = nullptr;
		for (TActorIterator<ALFVendorTerminal> It(GetWorld()); It; ++It)
		{
			// The medkit kiosk only: the Ferrite cache kiosk is the same class with bSellsFerrite set
			// (check 18). Picking the first vendor of either kind would test the wrong item here.
			if (*It && !(*It)->bSellsFerrite)
			{
				Vendor = *It;
				break;
			}
		}

		bool bVendorBought = false;
		bool bVendorCharged = false;
		bool bVendorAdded = false;
		int32 PaidFrom = 0;
		int32 CreditsAfter = 0;
		int32 MedkitsBefore = 0;
		int32 MedkitsAfter = 0;
		int32 Price = 0;
		if (Vendor)
		{
			const FVector SavedLocation = Pawn->GetActorLocation();
			Pawn->SetActorLocation(Vendor->GetActorLocation() + FVector(0.f, -200.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			Price = Vendor->MedkitPrice;
			const int32 CreditsBefore = Pawn->GetCredits();
			MedkitsBefore = Pawn->GetResourceCount(TEXT("Medkit"));

			// At the carried cap the purchase must be refused; the check proves the purchase itself,
			// so make one slot of room first and put the carried count back afterwards.
			const bool bStrippedOne = MedkitsBefore >= Vendor->MaxMedkits;
			if (bStrippedOne)
			{
				Pawn->RemoveResource(TEXT("Medkit"), 1);
			}
			MedkitsBefore = Pawn->GetResourceCount(TEXT("Medkit"));
			if (CreditsBefore < Price)
			{
				Pawn->AddCredits(Price - CreditsBefore);
			}
			PaidFrom = Pawn->GetCredits();

			// Production path: the interact gate re-checks range and authority, then the terminal
			// spends the price (SpendCredits refuses with no mutation when short).
			const bool bBought = Pawn->TryInteractWith(Vendor);
			CreditsAfter = Pawn->GetCredits();
			MedkitsAfter = Pawn->GetResourceCount(TEXT("Medkit"));
			bVendorBought = bBought;
			bVendorAdded = MedkitsAfter == MedkitsBefore + 1;
			bVendorCharged = CreditsAfter == PaidFrom - Price;

			// Undo: remove the bought medkit, restore the wallet exactly, put the pawn back.
			if (bBought)
			{
				Pawn->RemoveResource(TEXT("Medkit"), 1);
			}
			if (bStrippedOne)
			{
				Pawn->AddResource(TEXT("Medkit"), 1);
			}
			const int32 CreditsNow = Pawn->GetCredits();
			if (CreditsNow > CreditsBefore)
			{
				Pawn->SpendCredits(CreditsNow - CreditsBefore);
			}
			else if (CreditsNow < CreditsBefore)
			{
				Pawn->AddCredits(CreditsBefore - CreditsNow);
			}
			Pawn->SetActorLocation(SavedLocation, false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (bVendorBought && bVendorCharged && bVendorAdded)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 16 pass - supply terminal sold a Field Medkit for %d credits (credits %d -> %d, medkits %d -> %d)."),
				Price, PaidFrom, CreditsAfter, MedkitsBefore, MedkitsAfter);
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 16 FAILED - vendor=%d bought=%d charged=%d added=%d (credits %d -> %d, medkits %d -> %d, price %d)."),
				Vendor ? 1 : 0, bVendorBought ? 1 : 0, bVendorCharged ? 1 : 0, bVendorAdded ? 1 : 0,
				PaidFrom, CreditsAfter, MedkitsBefore, MedkitsAfter, Price);
		}
	}

	// Check 17: supply terminal carried cap - at 5 Field Medkits the terminal refuses the
	// purchase with nothing spent. Check 16 proves the purchase; this proves the cap gate.
	{
		ALFVendorTerminal* CapVendor = nullptr;
		for (TActorIterator<ALFVendorTerminal> It(GetWorld()); It; ++It)
		{
			// The medkit kiosk only: the Ferrite cache kiosk is the same class with bSellsFerrite set
			// (check 18). Picking the first vendor of either kind would test the wrong item here.
			if (*It && !(*It)->bSellsFerrite)
			{
				CapVendor = *It;
				break;
			}
		}
		bool bCapRefused = false;
		bool bCapNoCharge = false;
		bool bCapNoMedkit = false;
		int32 CapCreditsBefore = 0;
		int32 CapMedkitsBefore = 0;
		if (CapVendor)
		{
			const FVector SavedLocation = Pawn->GetActorLocation();
			Pawn->SetActorLocation(CapVendor->GetActorLocation() + FVector(0.f, -200.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			const int32 CreditsStart = Pawn->GetCredits();
			const int32 MedkitsStart = Pawn->GetResourceCount(TEXT("Medkit"));

			// Fill to the carried cap (the inventory has no natural clamp, the cap lives in the
			// terminal/workbench) and make sure there are credits to lose if the gate is missing.
			if (MedkitsStart < CapVendor->MaxMedkits)
			{
				Pawn->AddResource(TEXT("Medkit"), CapVendor->MaxMedkits - MedkitsStart);
			}
			if (Pawn->GetCredits() < CapVendor->MedkitPrice)
			{
				Pawn->AddCredits(CapVendor->MedkitPrice - Pawn->GetCredits());
			}
			CapCreditsBefore = Pawn->GetCredits();
			CapMedkitsBefore = Pawn->GetResourceCount(TEXT("Medkit"));

			const bool bBoughtAtCap = Pawn->TryInteractWith(CapVendor);
			bCapRefused = !bBoughtAtCap;
			bCapNoCharge = Pawn->GetCredits() == CapCreditsBefore;
			bCapNoMedkit = Pawn->GetResourceCount(TEXT("Medkit")) == CapMedkitsBefore;

			// Undo the setup exactly: carried medkits back to what they were, wallet back to
			// CreditsStart, pawn back where it stood.
			const int32 MedkitsNow = Pawn->GetResourceCount(TEXT("Medkit"));
			if (MedkitsNow > MedkitsStart)
			{
				Pawn->RemoveResource(TEXT("Medkit"), MedkitsNow - MedkitsStart);
			}
			else if (MedkitsNow < MedkitsStart)
			{
				Pawn->AddResource(TEXT("Medkit"), MedkitsStart - MedkitsNow);
			}
			const int32 CreditsNow = Pawn->GetCredits();
			if (CreditsNow > CreditsStart)
			{
				Pawn->SpendCredits(CreditsNow - CreditsStart);
			}
			else if (CreditsNow < CreditsStart)
			{
				Pawn->AddCredits(CreditsStart - CreditsNow);
			}
			Pawn->SetActorLocation(SavedLocation, false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (bCapRefused && bCapNoCharge && bCapNoMedkit)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 17 pass - supply terminal refused the purchase at the carried cap with nothing spent (credits %d, medkits %d)."),
				CapCreditsBefore, CapMedkitsBefore);
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 17 FAILED - vendor=%d refused=%d noCharge=%d noMedkit=%d (credits %d, medkits %d)."),
				CapVendor ? 1 : 0, bCapRefused ? 1 : 0, bCapNoCharge ? 1 : 0, bCapNoMedkit ? 1 : 0,
				CapCreditsBefore, CapMedkitsBefore);
		}
	}

	// Check 18: Ferrite cache kiosk - the second sink. Interacting with the bSellsFerrite terminal
	// spends FerritePrice credits and adds FerriteAmount Ferrite Shard; the wallet and inventory
	// are restored afterwards.
	{
		ALFVendorTerminal* CacheVendor = nullptr;
		for (TActorIterator<ALFVendorTerminal> It(GetWorld()); It; ++It)
		{
			if (*It && (*It)->bSellsFerrite)
			{
				CacheVendor = *It;
				break;
			}
		}
		bool bCacheBought = false;
		bool bCacheCharged = false;
		bool bCacheAdded = false;
		int32 CachePaidFrom = 0;
		int32 CacheCreditsAfter = 0;
		int32 CacheFerriteBefore = 0;
		int32 CacheFerriteAfter = 0;
		int32 CachePrice = 0;
		int32 CacheAmount = 0;
		if (CacheVendor)
		{
			const FVector SavedLocation = Pawn->GetActorLocation();
			Pawn->SetActorLocation(CacheVendor->GetActorLocation() + FVector(0.f, 200.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			CachePrice = CacheVendor->FerritePrice;
			CacheAmount = CacheVendor->FerriteAmount;
			const int32 CreditsStart = Pawn->GetCredits();
			const int32 FerriteStart = Pawn->GetResourceCount(TEXT("FerriteShard"));
			if (CreditsStart < CachePrice)
			{
				Pawn->AddCredits(CachePrice - CreditsStart);
			}
			CachePaidFrom = Pawn->GetCredits();
			CacheFerriteBefore = Pawn->GetResourceCount(TEXT("FerriteShard"));

			const bool bBought = Pawn->TryInteractWith(CacheVendor);
			CacheCreditsAfter = Pawn->GetCredits();
			CacheFerriteAfter = Pawn->GetResourceCount(TEXT("FerriteShard"));
			bCacheBought = bBought;
			bCacheCharged = CacheCreditsAfter == CachePaidFrom - CachePrice;
			bCacheAdded = CacheFerriteAfter == CacheFerriteBefore + CacheAmount;

			// Undo exactly: the cache was only bought, remove it again; restore the wallet to
			// CreditsStart and the pawn to where it stood.
			if (bBought && CacheFerriteAfter > FerriteStart)
			{
				Pawn->RemoveResource(TEXT("FerriteShard"), CacheFerriteAfter - FerriteStart);
			}
			const int32 CreditsNow = Pawn->GetCredits();
			if (CreditsNow > CreditsStart)
			{
				Pawn->SpendCredits(CreditsNow - CreditsStart);
			}
			else if (CreditsNow < CreditsStart)
			{
				Pawn->AddCredits(CreditsStart - CreditsNow);
			}
			Pawn->SetActorLocation(SavedLocation, false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (bCacheBought && bCacheCharged && bCacheAdded)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 18 pass - Ferrite cache kiosk sold %d Ferrite Shard for %d credits (credits %d -> %d, ferrite %d -> %d)."),
				CacheAmount, CachePrice, CachePaidFrom, CacheCreditsAfter, CacheFerriteBefore, CacheFerriteAfter);
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 18 FAILED - cacheVendor=%d bought=%d charged=%d added=%d (credits %d -> %d, ferrite %d -> %d, price %d, amount %d)."),
				CacheVendor ? 1 : 0, bCacheBought ? 1 : 0, bCacheCharged ? 1 : 0, bCacheAdded ? 1 : 0,
				CachePaidFrom, CacheCreditsAfter, CacheFerriteBefore, CacheFerriteAfter, CachePrice, CacheAmount);
		}
	}


	// Check 19: supply terminal insufficient funds - with fewer credits than MedkitPrice the terminal
	// must refuse the medkit purchase and leave both the wallet and the carried medkits untouched.
	// Together with checks 16 and 17 this covers all three money-path outcomes: success, cap gate, no funds.
	{
		ALFVendorTerminal* PoorVendor = nullptr;
		for (TActorIterator<ALFVendorTerminal> It(GetWorld()); It; ++It)
		{
			if (*It && !(*It)->bSellsFerrite)
			{
				PoorVendor = *It;
				break;
			}
		}
		bool bPoorRefused = false;
		bool bPoorNoCharge = false;
		bool bPoorNoMedkit = false;
		int32 PoorCreditsBefore = 0;
		int32 PoorMedkitsBefore = 0;
		if (PoorVendor && PoorVendor->MedkitPrice > 0)
		{
			const FVector SavedLocation = Pawn->GetActorLocation();
			Pawn->SetActorLocation(PoorVendor->GetActorLocation() + FVector(0.f, -200.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			const int32 CreditsStart = Pawn->GetCredits();
			const int32 MedkitsStart = Pawn->GetResourceCount(TEXT("Medkit"));
			// Drain the wallet to one credit short of the price; this setup must lose no other state.
			if (CreditsStart >= PoorVendor->MedkitPrice)
			{
				Pawn->SpendCredits(CreditsStart - (PoorVendor->MedkitPrice - 1));
			}
			// Make sure the purchase cannot also be refused by the carried cap.
			if (Pawn->GetResourceCount(TEXT("Medkit")) >= PoorVendor->MaxMedkits && PoorVendor->MaxMedkits > 0)
			{
				Pawn->RemoveResource(TEXT("Medkit"), Pawn->GetResourceCount(TEXT("Medkit")) - (PoorVendor->MaxMedkits - 1));
			}
			PoorCreditsBefore = Pawn->GetCredits();
			PoorMedkitsBefore = Pawn->GetResourceCount(TEXT("Medkit"));

			const bool bBought = Pawn->TryInteractWith(PoorVendor);
			bPoorRefused = !bBought;
			bPoorNoCharge = Pawn->GetCredits() == PoorCreditsBefore;
			bPoorNoMedkit = Pawn->GetResourceCount(TEXT("Medkit")) == PoorMedkitsBefore;

			// Undo the setup exactly: medkits back, wallet back, pawn back.
			const int32 MedkitsNow = Pawn->GetResourceCount(TEXT("Medkit"));
			if (MedkitsNow > MedkitsStart)
			{
				Pawn->RemoveResource(TEXT("Medkit"), MedkitsNow - MedkitsStart);
			}
			else if (MedkitsNow < MedkitsStart)
			{
				Pawn->AddResource(TEXT("Medkit"), MedkitsStart - MedkitsNow);
			}
			const int32 CreditsNow = Pawn->GetCredits();
			if (CreditsNow > CreditsStart)
			{
				Pawn->SpendCredits(CreditsNow - CreditsStart);
			}
			else if (CreditsNow < CreditsStart)
			{
				Pawn->AddCredits(CreditsStart - CreditsNow);
			}
			Pawn->SetActorLocation(SavedLocation, false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (bPoorRefused && bPoorNoCharge && bPoorNoMedkit)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 19 pass - supply terminal refused the medkit purchase with insufficient credits and nothing moved (credits %d, medkits %d)."),
				PoorCreditsBefore, PoorMedkitsBefore);
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 19 FAILED - vendor=%d refused=%d noCharge=%d noMedkit=%d (credits %d, medkits %d)."),
				PoorVendor ? 1 : 0, bPoorRefused ? 1 : 0, bPoorNoCharge ? 1 : 0, bPoorNoMedkit ? 1 : 0,
				PoorCreditsBefore, PoorMedkitsBefore);
		}
	}

	// Check 20: demolish authorization - a nearby structure owned by a different character must
	// be refused by the server path (no destruction, no material refund). The actor is spawned
	// beside the pawn and removed here; it never touches the persistent world document.
	{
		ALFStructure* Foreign = GetWorld()->SpawnActor<ALFStructure>(
			ALFStructure::StaticClass(),
			Pawn->GetActorLocation() + FVector(150.f, 0.f, 0.f),
			FRotator::ZeroRotator,
			FActorSpawnParameters());
		bool bForeignRefused = false;
		bool bForeignStanding = false;
		bool bForeignNoRefund = false;
		FString ForeignRefundId = TEXT("");
		FName ForeignRefundName = NAME_None;
		int32 ForeignRefundBefore = 0;
		if (Foreign)
		{
			Foreign->RestoreOwnership(TEXT("char_foreign_owner_probe"), TEXT("Foreign Probe"), TEXT("struct_222_333_444"));
			ForeignRefundName = Foreign->CostResourceId;
			ForeignRefundId = ForeignRefundName.ToString();
			ForeignRefundBefore = Pawn->GetResourceCount(ForeignRefundName);
			// The structure is within range on purpose: the refusal must come from ownership,
			// not from the range gate, so a regression in either place is distinguishable.
			const bool bDemolished = Pawn->TryDemolishTarget(Foreign);
			bForeignRefused = !bDemolished;
			bForeignStanding = IsValid(Foreign);
			bForeignNoRefund = Pawn->GetResourceCount(ForeignRefundName) == ForeignRefundBefore;
			if (IsValid(Foreign))
			{
				Foreign->Destroy();
			}
		}
		if (bForeignRefused && bForeignStanding && bForeignNoRefund)
		{
			++AuthorityChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 20 pass - non-owner demolish refused in range, structure still standing, no %s refund (carried %d)."),
				*ForeignRefundId, ForeignRefundBefore);
		}
		else
		{
			++AuthorityChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 20 FAILED - foreign=%d refused=%d standing=%d noRefund=%d (refund id %s, before %d)."),
				Foreign ? 1 : 0, bForeignRefused ? 1 : 0, bForeignStanding ? 1 : 0, bForeignNoRefund ? 1 : 0,
				*ForeignRefundId, ForeignRefundBefore);
		}
	}

	// Check 10 (deferred): damage the pawn now, verify out-of-combat regeneration later.
	if (Pawn->GetHealth() > 0)
	{
		Pawn->TakeDamage(20.f, FDamageEvent(), nullptr, Pawn);
		// Stop the predator from re-damaging the pawn mid-window (it resets the 8 s regen delay);
		// restored in CheckHealthRegenResult. Uses the engine's standard CanBeDamaged flag.
		Pawn->SetCanBeDamaged(false);
		HealthRegenBaselineHealth = Pawn->GetHealth();
		HealthRegenPawn = Pawn;
		GetWorldTimerManager().SetTimer(HealthRegenTimer, this, &ALFAutoTestReporter::CheckHealthRegenResult, 14.f, false);
	}

	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority self-check complete - %d passed, %d failed."), AuthorityChecksPassed, AuthorityChecksFailed);
}

void ALFAutoTestReporter::CheckHealthRegenResult()
{
	if (!HasAuthority())
	{
		return;
	}

	ALivingFrontierCharacter* Pawn = HealthRegenPawn.Get();
	if (Pawn)
	{
		Pawn->SetCanBeDamaged(true);
	}
	bool bPassed = false;
	FString Detail;
	if (Pawn)
	{
		const int32 HealthNow = Pawn->GetHealth();
		bPassed = HealthNow > HealthRegenBaselineHealth && HealthNow <= Pawn->GetMaxHealth();
		Detail = FString::Printf(TEXT("health %d -> %d (max %d)"), HealthRegenBaselineHealth, HealthNow, Pawn->GetMaxHealth());
	}
	else
	{
		Detail = TEXT("probe pawn disappeared");
	}

	if (bPassed)
	{
		++AuthorityChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority check 10 pass - out-of-combat health regen: %s."), *Detail);
	}
	else
	{
		++AuthorityChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: AUTHORITY CHECK 10 FAILED - out-of-combat health regen: %s."), *Detail);
	}

	// Re-print the summary: the harness reads the highest "complete" count from the server log.
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: authority self-check complete - %d passed, %d failed."), AuthorityChecksPassed, AuthorityChecksFailed);
}
void ALFAutoTestReporter::RunDiscoverySelfCheck()
{
	if (!HasAuthority())
	{
		return;
	}

	// Wait for a real possessed pawn, same rule as the harvest check: a check that never ran must
	// never be reported as a pass.
	//
	// KI-037: the server character's persisted journal fills up over runs, so the first pawn can
	// have charted every site and the check was skipped on every later run. Try every connected
	// pawn in turn and use the first one that still has an uncharted site; skip only when none has.
	ALivingFrontierCharacter* Pawn = nullptr;
	ALFDiscoverySite* Site = nullptr;
	bool bSawPawn = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		ALivingFrontierCharacter* Candidate = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
		if (!Candidate)
		{
			continue;
		}
		bSawPawn = true;
		for (TActorIterator<ALFDiscoverySite> SiteIt(GetWorld()); SiteIt; ++SiteIt)
		{
			// Must pick a site this character has NOT already charted (the journal persists).
			if (!Candidate->HasDiscovered(SiteIt->SiteId))
			{
				Pawn = Candidate;
				Site = *SiteIt;
				break;
			}
		}
		if (Site)
		{
			break;
		}
	}

	if (!bSawPawn)
	{
		GetWorldTimerManager().SetTimer(DiscoveryCheckTimer, this, &ALFAutoTestReporter::RunDiscoverySelfCheck, 2.f, false);
		return;
	}
	if (!Site)
	{
		// KI-037: the check runs on a 14 s timer that can land before the clients have joined - at
		// that moment only the server pawn exists, and its persisted journal holds every site. Retry
		// a few times (2 s apart) so a freshly joined client with an empty journal gets a chance
		// before the check gives up.
		if (DiscoverySkipRetries < 40)
		{
			++DiscoverySkipRetries;
			GetWorldTimerManager().SetTimer(DiscoveryCheckTimer, this, &ALFAutoTestReporter::RunDiscoverySelfCheck, 2.f, false);
			return;
		}
		UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: discovery self-check skipped - no client with an uncharted journal connected within 80 s (connected pawns may all have full journals)."));
		bDiscoverySelfCheckSettled = true;
		return;
	}
	DiscoverySkipRetries = 0;

	// Check D needs a second connected character that has not charted this site. Clients can
	// still be joining when the 14 s timer fires, so wait (2 s up to 10 times) before mutating
	// anything. If only one character is connected, run checks A-C after the wait and let D skip.
	bool bHasSecondFresh = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		ALivingFrontierCharacter* Candidate = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
		if (Candidate && Candidate != Pawn && !Candidate->HasDiscovered(Site->SiteId))
		{
			bHasSecondFresh = true;
			break;
		}
	}
	if (!bHasSecondFresh && DiscoverySecondWaitRetries < 40)
	{
		++DiscoverySecondWaitRetries;
		GetWorldTimerManager().SetTimer(DiscoveryCheckTimer, this, &ALFAutoTestReporter::RunDiscoverySelfCheck, 2.f, false);
		return;
	}
	DiscoverySecondWaitRetries = 0;

	const FVector DiscoveryPawnStart = Pawn->GetActorLocation();

	// The scan verb is gated on the scanner, which is crafted in normal play. Granting it here is
	// the test setup, not the thing under test: what is being verified is the discovery gate.
	if (!Pawn->HasScanner())
	{
		Pawn->GrantScanner();
	}

	const int32 JournalBefore = Pawn->GetDiscoveryCount();
	const int32 CreditsBefore = Pawn->GetCredits();
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: discovery self-check using uncharted site '%s' (journal starts at %d)."),
		*Site->SiteId.ToString(), JournalBefore);

	// Check A (must fail): out of scan range, the server refuses to record a discovery.
	Pawn->SetActorLocation(Site->GetActorLocation() + FVector(100000.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	const bool bFarScan = Pawn->TryScanTarget(Site);
	const bool bFarRecorded = Pawn->HasDiscovered(Site->SiteId);
	if (bFarScan || bFarRecorded || Pawn->GetDiscoveryCount() != JournalBefore)
	{
		++DiscoveryChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DISCOVERY CHECK A FAILED - out-of-range scan recorded a discovery (journal %d -> %d)."),
			JournalBefore, Pawn->GetDiscoveryCount());
	}
	else
	{
		++DiscoveryChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: discovery check A pass - out-of-range scan refused."));
	}

	// Check B (must succeed): in range, the same production gate records the site and pays once.
	Pawn->SetActorLocation(Site->GetActorLocation() + FVector(0.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
	const bool bNearScan = Pawn->TryScanTarget(Site);
	const int32 JournalAfter = Pawn->GetDiscoveryCount();
	if (!bNearScan || !Pawn->HasDiscovered(Site->SiteId) || JournalAfter != JournalBefore + 1)
	{
		++DiscoveryChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DISCOVERY CHECK B FAILED - in-range scan not recorded (site '%s', journal %d -> %d)."),
			*Site->SiteId.ToString(), JournalBefore, JournalAfter);
	}
	else
	{
		++DiscoveryChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: discovery check B pass - in-range scan recorded '%s', journal %d -> %d, credits %d -> %d."),
			*Site->SiteId.ToString(), JournalBefore, JournalAfter, CreditsBefore, Pawn->GetCredits());
	}

	// Check C (must fail): re-scanning the same site is a no-op. This is the anti-farm guard: a
	// player who stands on a site cannot keep collecting XP by pressing F.
	const int32 CreditsAfterFirst = Pawn->GetCredits();
	const bool bRepeatScan = Pawn->TryScanTarget(Site);
	if (bRepeatScan || Pawn->GetDiscoveryCount() != JournalAfter || Pawn->GetCredits() != CreditsAfterFirst)
	{
		++DiscoveryChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DISCOVERY CHECK C FAILED - repeat scan paid again (journal %d, credits %d -> %d)."),
			Pawn->GetDiscoveryCount(), CreditsAfterFirst, Pawn->GetCredits());
	}
	else
	{
		++DiscoveryChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: discovery check C pass - repeat scan of a charted site paid nothing."));
	}

	// Check D (must succeed): the site is now charted in the world (bDiscovered is true), but
	// discovery is per character. A second fresh character scanning the same site must still
	// record it and be paid once in its own journal. This guards shared-world multiplayer sites:
	// the first player must not permanently lock every other player out of charting the site.
	ALivingFrontierCharacter* SecondPawn = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		ALivingFrontierCharacter* Candidate = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
		if (Candidate && Candidate != Pawn && !Candidate->HasDiscovered(Site->SiteId))
		{
			SecondPawn = Candidate;
			break;
		}
	}
	if (SecondPawn)
	{
		if (!SecondPawn->HasScanner())
		{
			SecondPawn->GrantScanner();
		}
		const FVector SecondStart = SecondPawn->GetActorLocation();
		const int32 SecondJournalBefore = SecondPawn->GetDiscoveryCount();
		const int32 SecondCreditsBefore = SecondPawn->GetCredits();
		SecondPawn->SetActorLocation(Site->GetActorLocation() + FVector(0.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
		const bool bSecondScan = SecondPawn->TryScanTarget(Site);
		const bool bSecondOwned = SecondPawn->HasDiscovered(Site->SiteId);
		const int32 SecondJournalAfter = SecondPawn->GetDiscoveryCount();
		const int32 SecondCreditsAfter = SecondPawn->GetCredits();
		if (!bSecondScan || !bSecondOwned || SecondJournalAfter != SecondJournalBefore + 1
			|| SecondCreditsAfter != SecondCreditsBefore + Site->CreditReward)
		{
			++DiscoveryChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DISCOVERY CHECK D FAILED - second character could not chart the same world site '%s' (journal %d -> %d, credits %d -> %d, scan=%d, recorded=%d)."),
				*Site->SiteId.ToString(), SecondJournalBefore, SecondJournalAfter, SecondCreditsBefore, SecondCreditsAfter,
				bSecondScan ? 1 : 0, bSecondOwned ? 1 : 0);
		}
		else
		{
			++DiscoveryChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: discovery check D pass - second character charted the already-known site '%s' (journal %d -> %d, credits %d -> %d)."),
				*Site->SiteId.ToString(), SecondJournalBefore, SecondJournalAfter, SecondCreditsBefore, SecondCreditsAfter);
		}

		// Check E (must succeed): full-survey completion bonus. On a temporary journal containing
		// every site except one, scanning that last site must record it, pay its per-site reward,
		// and add the one-time completion bonus (credits and XP). The journal and wallet are then
		// restored to their values before E (XP is not restored; this is an ephemeral test client).
		ALFDiscoverySite* LastSite = nullptr;
		TArray<FName> SiteIds;
		if (UWorld* World = GetWorld())
		{
			for (TActorIterator<ALFDiscoverySite> It(World); It; ++It)
			{
				SiteIds.Add(It->SiteId);
				if (!SecondPawn->HasDiscovered(It->SiteId))
				{
					LastSite = *It;
				}
			}
		}
		if (LastSite && SiteIds.Num() > 1)
		{
			const TArray<FString> SavedJournal = SecondPawn->GetDiscoveries();
			TArray<FString> PreFill;
			for (const FName SiteId : SiteIds)
			{
				if (SiteId != LastSite->SiteId)
				{
					PreFill.Add(SiteId.ToString());
				}
			}
			const int32 CreditsBeforeE = SecondPawn->GetCredits();
			const int32 XpBeforeE = SecondPawn->GetXp();
			ALFChatRelay* SurveyRelay = ALFChatRelay::Get(GetWorld());
			const int32 SurveyChatBefore = SurveyRelay ? SurveyRelay->AcceptedCount : 0;
			SecondPawn->RestoreDiscoveries(PreFill);
			SecondPawn->SetActorLocation(LastSite->GetActorLocation() + FVector(0.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
			const bool bLastScan = SecondPawn->TryScanTarget(LastSite);
			const int32 CreditsAfterE = SecondPawn->GetCredits();
			const int32 XpAfterE = SecondPawn->GetXp();
			const bool bSurveyAnnounced = SurveyRelay && SurveyRelay->AcceptedCount == SurveyChatBefore + 1
				&& SurveyRelay->Lines.Num() > 0
				&& SurveyRelay->Lines.Last().Speaker == TEXT("FRONTIER")
				&& SurveyRelay->Lines.Last().Text.Contains(TEXT("charted every discovery site"));
			const bool bSurveyDone = bLastScan && SecondPawn->HasDiscovered(LastSite->SiteId)
				&& SecondPawn->GetDiscoveryCount() == SiteIds.Num()
				&& CreditsAfterE == CreditsBeforeE + LastSite->CreditReward + LastSite->SurveyCompletionCreditReward
				&& XpAfterE == XpBeforeE + LastSite->XpReward + LastSite->SurveyCompletionXpReward
				&& bSurveyAnnounced;
			if (bSurveyDone)
			{
				++DiscoveryChecksPassed;
				UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: discovery check E pass - full survey paid the site reward and completion bonus (sites %d, credits %d -> %d, xp %d -> %d, bonus %d credits / %d xp)."),
					SiteIds.Num(), CreditsBeforeE, CreditsAfterE, XpBeforeE, XpAfterE,
					LastSite->SurveyCompletionCreditReward, LastSite->SurveyCompletionXpReward);
			}
			else
			{
				++DiscoveryChecksFailed;
				UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DISCOVERY CHECK E FAILED - full survey did not pay the expected bonus or announce it (scan=%d announced=%d sites=%d/%d, credits %d -> %d expected +%d, xp %d -> %d expected +%d)."),
					bLastScan ? 1 : 0, bSurveyAnnounced ? 1 : 0, SecondPawn->GetDiscoveryCount(), SiteIds.Num(),
					CreditsBeforeE, CreditsAfterE, LastSite->CreditReward + LastSite->SurveyCompletionCreditReward,
					XpBeforeE, XpAfterE, LastSite->XpReward + LastSite->SurveyCompletionXpReward);
			}
			// Undo the temporary journal and wallet so later probes see the post-D state.
			SecondPawn->RestoreDiscoveries(SavedJournal);
			const int32 CreditsNow = SecondPawn->GetCredits();
			if (CreditsNow > CreditsBeforeE)
			{
				SecondPawn->SpendCredits(CreditsNow - CreditsBeforeE);
			}
			else if (CreditsNow < CreditsBeforeE)
			{
				SecondPawn->AddCredits(CreditsBeforeE - CreditsNow);
			}
		}
		else
		{
			UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: discovery check E skipped - no second fresh character or fewer than two discovery sites."));
		}

		// Check F (must succeed): the full-survey capstone mission. With all five previous
		// missions completed and a full journal, one mission evaluation must complete The Whole
		// Basin and pay its 150 credits / 300 XP exactly once. Missions/journal/credits are
		// restored; XP is not restored on this ephemeral test client.
		ULFMissionComponent* Missions = SecondPawn->GetMissions();
		if (Missions && SiteIds.Num() > 0)
		{
			const TArray<FString> SavedMissions = SecondPawn->GetCompletedMissions();
			const TArray<FString> SavedJournalF = SecondPawn->GetDiscoveries();
			TArray<FString> WithPrereqs = SavedMissions;
			TArray<FString> Prereqs = {
				TEXT("mission_first_light"), TEXT("mission_foothold"), TEXT("mission_cartographer"),
				TEXT("mission_frontier_steward"), TEXT("mission_long_survey"), TEXT("mission_deep_survey"), TEXT("mission_beacon_of_hope")
			};
			for (const FString& Id : Prereqs)
			{
				if (!WithPrereqs.Contains(Id))
				{
					WithPrereqs.Add(Id);
				}
			}
			TArray<FString> FullJournal;
			for (const FName SiteId : SiteIds)
			{
				FullJournal.Add(SiteId.ToString());
			}
			const int32 CreditsBeforeF = SecondPawn->GetCredits();
			const int32 XpBeforeF = SecondPawn->GetXp();
			ALFChatRelay* MissionRelay = ALFChatRelay::Get(GetWorld());
			const int32 MissionChatBefore = MissionRelay ? MissionRelay->AcceptedCount : 0;
			SecondPawn->RestoreMissions(WithPrereqs);
			SecondPawn->RestoreDiscoveries(FullJournal);
			Missions->EvaluateNow();
			const bool bMissionAnnounced = MissionRelay && MissionRelay->AcceptedCount == MissionChatBefore + 1
				&& MissionRelay->Lines.Num() > 0
				&& MissionRelay->Lines.Last().Speaker == TEXT("FRONTIER")
				&& MissionRelay->Lines.Last().Text.Contains(TEXT("The Whole Basin"));
			const bool bMissionDone = SecondPawn->HasCompletedMission(TEXT("mission_whole_basin"))
				&& Missions->GetLastCompletedCount() == 1
				&& SecondPawn->GetCredits() == CreditsBeforeF + 150
				&& SecondPawn->GetXp() == XpBeforeF + 300
				&& bMissionAnnounced;
			if (bMissionDone)
			{
				++DiscoveryChecksPassed;
				UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: discovery check F pass - The Whole Basin completed on a full journal with all prerequisites, paying 150 credits / 300 XP (credits %d -> %d, xp %d -> %d)."),
					CreditsBeforeF, SecondPawn->GetCredits(), XpBeforeF, SecondPawn->GetXp());
			}
			else
			{
				++DiscoveryChecksFailed;
				UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DISCOVERY CHECK F FAILED - The Whole Basin did not pay exactly 150 credits / 300 XP or announce it (done=%d announced=%d count=%d, credits %d -> %d, xp %d -> %d)."),
					SecondPawn->HasCompletedMission(TEXT("mission_whole_basin")) ? 1 : 0, bMissionAnnounced ? 1 : 0, Missions->GetLastCompletedCount(),
					CreditsBeforeF, SecondPawn->GetCredits(), XpBeforeF, SecondPawn->GetXp());
			}
			SecondPawn->RestoreMissions(SavedMissions);
			SecondPawn->RestoreDiscoveries(SavedJournalF);
			const int32 CreditsNow = SecondPawn->GetCredits();
			if (CreditsNow > CreditsBeforeF)
			{
				SecondPawn->SpendCredits(CreditsNow - CreditsBeforeF);
			}
			else if (CreditsNow < CreditsBeforeF)
			{
				SecondPawn->AddCredits(CreditsBeforeF - CreditsNow);
			}
		}
		else
		{
			UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: discovery check F skipped - no mission component or no discovery sites."));
		}

		// Check G (must succeed): the Aether Beacon mission. With the first five missions
		// completed and a standing Beacon owned by this client, one evaluation must complete
		// Beacon of Hope and pay 120 credits / 250 XP. The probe beacon, missions and credits are
		// restored; XP is not restored on this ephemeral test client.
		if (Missions && SiteIds.Num() > 0)
		{
			const TArray<FString> SavedMissionsG = SecondPawn->GetCompletedMissions();
			TArray<FString> WithPrereqsG = SavedMissionsG;
			TArray<FString> PrereqsG = {
				TEXT("mission_first_light"), TEXT("mission_foothold"), TEXT("mission_cartographer"),
				TEXT("mission_frontier_steward"), TEXT("mission_long_survey"), TEXT("mission_deep_survey")
			};
			for (const FString& Id : PrereqsG)
			{
				if (!WithPrereqsG.Contains(Id))
				{
					WithPrereqsG.Add(Id);
				}
			}
			const FString OwnerName = SecondPawn->GetPlayerState() ? SecondPawn->GetPlayerState()->GetPlayerName() : SecondPawn->GetName();
			const FString OwnerId = ULFPersistenceComponent::MakeCharacterId(OwnerName);
			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ALFStructure* ProbeBeacon = GetWorld()->SpawnActor<ALFStructure>(
				ALFStructure::StaticClass(), SecondPawn->GetActorLocation() + FVector(150.f, 0.f, 0.f),
				FRotator::ZeroRotator, SpawnParams);
			const int32 CreditsBeforeG = SecondPawn->GetCredits();
			const int32 XpBeforeG = SecondPawn->GetXp();
			ALFChatRelay* BeaconRelay = ALFChatRelay::Get(GetWorld());
			const int32 BeaconChatBefore = BeaconRelay ? BeaconRelay->AcceptedCount : 0;
			if (ProbeBeacon)
			{
				ProbeBeacon->RestoreOwnership(OwnerId, OwnerName, TEXT("structb_222_333_444"));
			}
			SecondPawn->RestoreMissions(WithPrereqsG);
			Missions->EvaluateNow();
			const bool bBeaconAnnounced = BeaconRelay && BeaconRelay->AcceptedCount == BeaconChatBefore + 1
				&& BeaconRelay->Lines.Num() > 0
				&& BeaconRelay->Lines.Last().Speaker == TEXT("FRONTIER")
				&& BeaconRelay->Lines.Last().Text.Contains(TEXT("Beacon of Hope"));
			const bool bBeaconDone = ProbeBeacon && SecondPawn->HasCompletedMission(TEXT("mission_beacon_of_hope"))
				&& Missions->GetLastCompletedCount() == 1
				&& SecondPawn->GetCredits() == CreditsBeforeG + 120
				&& SecondPawn->GetXp() == XpBeforeG + 250
				&& bBeaconAnnounced;
			if (bBeaconDone)
			{
				++DiscoveryChecksPassed;
				UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: discovery check G pass - Beacon of Hope completed with a standing owned Beacon, paying 120 credits / 250 XP (credits %d -> %d, xp %d -> %d)."),
					CreditsBeforeG, SecondPawn->GetCredits(), XpBeforeG, SecondPawn->GetXp());
			}
			else
			{
				++DiscoveryChecksFailed;
				UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DISCOVERY CHECK G FAILED - Beacon of Hope did not complete/pay/announce (beacon=%d done=%d announced=%d count=%d, credits %d -> %d, xp %d -> %d)."),
					ProbeBeacon ? 1 : 0, SecondPawn->HasCompletedMission(TEXT("mission_beacon_of_hope")) ? 1 : 0,
					bBeaconAnnounced ? 1 : 0, Missions->GetLastCompletedCount(),
					CreditsBeforeG, SecondPawn->GetCredits(), XpBeforeG, SecondPawn->GetXp());
			}
			if (ProbeBeacon)
			{
				ProbeBeacon->Destroy();
			}
			SecondPawn->RestoreMissions(SavedMissionsG);
			const int32 CreditsNow = SecondPawn->GetCredits();
			if (CreditsNow > CreditsBeforeG)
			{
				SecondPawn->SpendCredits(CreditsNow - CreditsBeforeG);
			}
			else if (CreditsNow < CreditsBeforeG)
			{
				SecondPawn->AddCredits(CreditsBeforeG - CreditsNow);
			}
		}
		else
		{
			UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: discovery check G skipped - no mission component or no discovery sites."));
		}

		SecondPawn->SetActorLocation(SecondStart, false, nullptr, ETeleportType::TeleportPhysics);
	}
	else
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: discovery check D skipped - no second connected character with an empty journal for site '%s'."), *Site->SiteId.ToString());
	}

	// The check teleported this pawn to a site (and 100000 cm away for check A); put it back so
	// the probes that run after this one (and a client whose pawn this was) are not disturbed.
	Pawn->SetActorLocation(DiscoveryPawnStart, false, nullptr, ETeleportType::TeleportPhysics);
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: discovery self-check complete - %d passed, %d failed (journal now %d site(s))."),
		DiscoveryChecksPassed, DiscoveryChecksFailed, Pawn->GetDiscoveryCount());
	bDiscoverySelfCheckSettled = true;
}

void ALFAutoTestReporter::RunBuildPersistSelfCheck()
{
	if (!HasAuthority())
	{
		return;
	}

	ALivingFrontierCharacter* Pawn = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			Pawn = Cast<ALivingFrontierCharacter>(PC->GetPawn());
			if (Pawn)
			{
				break;
			}
		}
	}

	if (!Pawn)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: build self-check skipped - no player pawn."));
		return;
	}

	ALFSettlementRegistry* Registry = ALFSettlementRegistry::GetOrCreate(GetWorld());
	if (!Registry)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: build self-check skipped - no settlement registry."));
		return;
	}

	// The world must have been read before it can be safely written. SaveWorld refuses to run
	// until bWorldLoaded is set, precisely so a failed load cannot truncate a good document, so
	// asserting this first stops the check from reporting a save failure that is really a
	// successful guard.
	if (!Registry->HasLoadedWorld())
	{
		// The world document is loaded asynchronously from Nakama. This check runs on a fixed
		// 22 s timer and can fire a moment before a slow load finishes (KI-036: once observed
		// 0.37 s before the restore completed). Wait for the load instead of failing at once -
		// up to 15 x 2 s = 30 s extra - and only then report check A as failed.
		if (++BuildCheckLoadAttempts <= 15)
		{
			GetWorldTimerManager().SetTimer(BuildCheckTimer, this, &ALFAutoTestReporter::RunBuildPersistSelfCheck, 2.f, false);
			return;
		}
		++BuildChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: BUILD CHECK A FAILED - world document was never loaded after %d wait(s), so no save can be trusted."),
			BuildCheckLoadAttempts);
		return;
	}
	++BuildChecksPassed;
	WorldStructuresRestored = Registry->GetRestoredStructureCount();
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: build check A pass - world document loaded (%d structure(s) restored at boot)."),
		WorldStructuresRestored);

	// Stand somewhere clear so the placement trace lands on open ground rather than inside a
	// resource node or an existing building, which would make the site dependent on map layout.
	Pawn->SetActorLocation(Pawn->GetActorLocation() + FVector(0.f, 0.f, 200.f), false, nullptr, ETeleportType::TeleportPhysics);

	const ALFStructure* Defaults = GetDefault<ALFStructure>();
	if (!Defaults)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: build self-check skipped - no ALFStructure defaults."));
		return;
	}

	// Check B (must fail): with the cost stripped away, the shipped gate refuses the build.
	// Driving TryBuildAt rather than constructing an actor by hand is the whole point: it is the
	// same entry point ServerBuild_Implementation uses, so a pass here covers the real path.
	const FName CostId = Defaults->CostResourceId;
	const int32 Held = Pawn->GetResourceCount(CostId);
	if (Held > 0)
	{
		// Cannot prove the refusal while the pawn holds stock, and burning it could break the
		// player's real inventory. Record the skip honestly rather than reporting a false pass.
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: build check B skipped - pawn already holds %d x %s, so the under-funded refusal cannot be isolated."),
			Held, *CostId.ToString());
	}
	else
	{
		const AActor* Refused = Pawn->TryBuildAt(Pawn->GetActorLocation());
		if (Refused != nullptr)
		{
			++BuildChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: BUILD CHECK B FAILED - an unaffordable build was accepted."));
		}
		else
		{
			++BuildChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: build check B pass - unaffordable build refused."));
		}
	}

	// Test setup, not the thing under test: the cost is granted so the build can proceed. What
	// is being verified is that a completed build reaches the world document.
	Pawn->AddResource(CostId, Defaults->CostAmount + 4);

	// The pawn's position was inherited from the harvest checks, which teleport it next to the
	// first resource node. In a persistent world that node can be inside another player's
	// settlement, where the ownership gate correctly refuses the funded build (observed in the
	// packaged -lfautotest run: "construction transaction declined" inside settlement_-48_45).
	// Pick a site the builder is allowed to use: first sweep the pawn's facing around, then step
	// outward in rings. This is test setup only; checks A/B/C still exercise the production gates.
	FVector BuildSite = Pawn->FindBuildSite();
	const FString SiteBuilderName = Pawn->GetPlayerState() ? Pawn->GetPlayerState()->GetPlayerName() : FString();
	const FString SiteBuilderOwnerId = ULFPersistenceComponent::MakeCharacterId(SiteBuilderName);
	if (Registry && !SiteBuilderOwnerId.IsEmpty())
	{
		FString SiteSettlement;
		for (int32 Turn = 0; Turn < 16 && !Registry->CanBuildAt(BuildSite, SiteBuilderOwnerId, SiteSettlement); ++Turn)
		{
			Pawn->SetActorRotation(FRotator(0.f, Pawn->GetActorRotation().Yaw + 22.5f, 0.f));
			BuildSite = Pawn->FindBuildSite();
		}
		for (int32 Ring = 1; Ring <= 8 && !Registry->CanBuildAt(BuildSite, SiteBuilderOwnerId, SiteSettlement); ++Ring)
		{
			const FVector Origin = Pawn->GetActorLocation();
			for (int32 Dir = 0; Dir < 12 && !Registry->CanBuildAt(BuildSite, SiteBuilderOwnerId, SiteSettlement); ++Dir)
			{
				const float Angle = (2.f * PI * Dir) / 12.f;
				const float Radius = Ring * 3000.f;
				const FVector Candidate = Origin + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
				Pawn->SetActorLocation(Candidate, false, nullptr, ETeleportType::TeleportPhysics);
				Pawn->SetActorRotation(FRotator(0.f, FMath::RadiansToDegrees(Angle), 0.f));
				BuildSite = Pawn->FindBuildSite();
			}
		}
	}
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: build self-check using site %s for owner '%s'."),
		*BuildSite.ToCompactString(), *SiteBuilderOwnerId);

	BuildStructuresBefore = Registry->GetRestoredStructureCount();
	BuildSaveSeqBaseline = Registry->GetWorldSaveSeq();

	const int32 BuiltBefore = Pawn->GetStructuresBuilt();
	AActor* Built = Pawn->TryBuildAt(BuildSite);
	const int32 BuiltAfter = Pawn->GetStructuresBuilt();

	// Check C (must succeed): the production build verb spawns a structure and counts it.
	if (!Built || BuiltAfter != BuiltBefore + 1)
	{
		++BuildChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: BUILD CHECK C FAILED - funded build did not produce a structure (built %d -> %d, actor %s)."),
			BuiltBefore, BuiltAfter, Built ? TEXT("present") : TEXT("null"));
		return;
	}
	++BuildChecksPassed;
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: build check C pass - structure '%s' built at %s (owner '%s')."),
		*Cast<ALFStructure>(Built)->GetStructureId(),
		*Built->GetActorLocation().ToCompactString(),
		*Cast<ALFStructure>(Built)->GetOwnerId());
	BuiltCheckStructure = Cast<ALFStructure>(Built);

	// The save is debounced by two seconds, so this check is completed later by
	// VerifyBuildPersistSave rather than here.
	GetWorldTimerManager().SetTimer(BuildCheckTimer, this, &ALFAutoTestReporter::VerifyBuildPersistSave, 5.f, false);
}

void ALFAutoTestReporter::VerifyBuildPersistSave()
{
	if (!HasAuthority())
	{
		return;
	}

	ALFSettlementRegistry* Registry = ALFSettlementRegistry::GetOrCreate(GetWorld());
	if (!Registry)
	{
		return;
	}

	const int32 SeqNow = Registry->GetWorldSaveSeq();

	// Check D (must succeed): building drove a world write. The sequence is the honest signal -
	// it advances only when SaveWorld actually serialises and issues the RPC, so it cannot be
	// satisfied by the actor merely existing.
	if (SeqNow <= BuildSaveSeqBaseline)
	{
		++BuildChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: BUILD CHECK D FAILED - building did not issue a world save (seq stayed %d)."),
			SeqNow);
	}
	else
	{
		++BuildChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: build check D pass - building issued a world save (seq %d -> %d)."),
			BuildSaveSeqBaseline, SeqNow);
	}

	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: build self-check complete - %d passed, %d failed (world save seq %d)."),
		BuildChecksPassed, BuildChecksFailed, SeqNow);

	RunDemolishSelfCheck();
}

void ALFAutoTestReporter::RunDemolishSelfCheck()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	ALFSettlementRegistry* Registry = ALFSettlementRegistry::GetOrCreate(GetWorld());
	ALivingFrontierCharacter* Pawn = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			Pawn = Cast<ALivingFrontierCharacter>(PC->GetPawn());
			if (Pawn)
			{
				break;
			}
		}
	}
	if (!Registry || !Pawn)
	{
		UE_LOG(LogLFGameplay, Warning, TEXT("LFAutoTest SERVER: demolish self-check skipped - no registry or pawn."));
		return;
	}

	// A throwaway structure built for this check, not one of the world's real buildings: the
	// check must not change the persistent world it is verifying. It is spawned, registered and
	// removed in the same tick, so no debounced save can observe it in between.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Site = Pawn->GetActorLocation() + FVector(0.f, 300.f, 0.f);
	ALFStructure* Subject = GetWorld()->SpawnActor<ALFStructure>(
		ALFStructure::StaticClass(), Site, FRotator::ZeroRotator, Params);
	if (!Subject)
	{
		++DemolishChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DEMOLISH CHECK E FAILED - could not spawn a probe structure."));
		return;
	}

	const FString OwnerId = TEXT("lf_demolish_check_owner");
	const FString OwnerName = TEXT("Demolition Check");
	Subject->RestoreOwnership(OwnerId, OwnerName, TEXT("demolish_check_probe"));
	// Registered so the settlement bookkeeping is exercised too: a completed structure joins a
	// settlement, and demolition must take it back out again rather than leaving the count high.
	Registry->RegisterStructure(Subject, OwnerId, OwnerName);

	// Check E: an id that does not own the building must be refused, and the building survive.
	if (Subject->CanBeDemolishedBy(TEXT("someone_else")) || Subject->Demolish(TEXT("someone_else")) || !IsValid(Subject))
	{
		++DemolishChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DEMOLISH CHECK E FAILED - a non-owner removed a structure."));
	}
	else
	{
		++DemolishChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: demolish check E pass - non-owner refused, structure still standing."));
	}

	// Check F: the owner can remove it, and the actor is actually gone (not merely flagged).
	const bool bRemoved = Subject->Demolish(OwnerId);
	if (!bRemoved || IsValid(Subject))
	{
		++DemolishChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DEMOLISH CHECK F FAILED - owner could not demolish (returned %s, actor %s)."),
			bRemoved ? TEXT("true") : TEXT("false"), IsValid(Subject) ? TEXT("still valid") : TEXT("destroyed"));
	}
	else
	{
		++DemolishChecksPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: demolish check F pass - owner removed the structure."));
	}

	// Check G: a genuinely built structure (the one the build persistence check just created)
	// is removed by its owner through the same production gate a player uses. Unlike the
	// throwaway probe above, this is a real change to the world document, so the restart
	// harness can assert the reduction survives a fresh process.
	ALFStructure* Built = BuiltCheckStructure.Get();
	if (!Built)
	{
		++DemolishChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DEMOLISH CHECK G FAILED - the structure built by the build check is gone already."));
	}
	else
	{
		// T-176: a predator lunge launches the pawn (ALFCreature: LaunchCharacter, ~900 cm/s) and
		// can push it past the 500 cm demolish range gate between the build check and this check
		// (seen 2026-12-30 in the packaged headless run: "struct_552_606_448 is 1137 cm away
		// (max 500)" right after the pawn took a predator hit). Stand the owner back beside the
		// structure it built before trying the production demolish verb, so the check tests the
		// demolish gate rather than the pawn's luck with predators.
		Pawn->SetActorLocation(Built->GetActorLocation() + FVector(150.f, 0.f, -150.f), false, nullptr, ETeleportType::TeleportPhysics);
		const FString BuiltId = Built->GetStructureId();
		const int32 FerriteBeforeDemolish = Pawn->GetResourceCount(TEXT("FerriteShard"));
		const int32 RefundExpected = Built->CostAmount / 2;
		const bool bBuiltRemoved = Pawn->TryDemolishTarget(Built);
		const int32 FerriteAfterDemolish = Pawn->GetResourceCount(TEXT("FerriteShard"));
		if (!bBuiltRemoved || IsValid(Built) || FerriteAfterDemolish != FerriteBeforeDemolish + RefundExpected)
		{
			++DemolishChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DEMOLISH CHECK G FAILED - owner could not demolish built structure '%s' (returned %s, actor %s, ferrite %d -> %d, expected +%d)."),
				*BuiltId, bBuiltRemoved ? TEXT("true") : TEXT("false"), IsValid(Built) ? TEXT("still valid") : TEXT("destroyed"), FerriteBeforeDemolish, FerriteAfterDemolish, RefundExpected);
		}
		else
		{
			++DemolishChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: demolish check G pass - built structure '%s' removed by its owner (refund %d ferrite)."), *BuiltId, FerriteAfterDemolish - FerriteBeforeDemolish);
		}
	}

	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: demolish self-check complete - %d passed, %d failed."),
		DemolishChecksPassed, DemolishChecksFailed);
}

void ALFAutoTestReporter::ArmRpcProbe()
{
	if (!HasAuthority() || bRpcProbeActive || RpcProbePassed || RpcProbeFailed)
	{
		return;
	}

	// Find a remote (client-owned) pawn. On a listen server the host's controller is local and each
	// client's controller is not, so a non-local controller is a genuine remote client. The host's
	// own pawn would not exercise the client -> server RPC path at all.
	ALivingFrontierCharacter* RemotePawn = nullptr;
	APlayerController* RemotePC = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || PC->IsLocalController())
		{
			continue;
		}
		if (ALivingFrontierCharacter* Candidate = Cast<ALivingFrontierCharacter>(PC->GetPawn()))
		{
			RemotePawn = Candidate;
			RemotePC = PC;
			break;
		}
	}

	if (!RemotePawn)
	{
		// Keep waiting: a client may join at any point in a long soak run (KI-016). Giving up after a
		// fixed window reported a false failure when clients connected later than the window, which
		// reads as "RPC broken" when in fact the probe never ran. Only a fired probe decides pass/fail.
		++RpcProbeAttempts;
		if (RpcProbeAttempts % 30 == 0)
		{
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: RPC probe still waiting for a remote client pawn (%d attempts, %.0fs)."),
				RpcProbeAttempts, RpcProbeAttempts * 2.0);
		}
		GetWorldTimerManager().SetTimer(RpcProbeTimer, this, &ALFAutoTestReporter::ArmRpcProbe, 2.f, false);
		return;
	}

	// Pick a node the client can actually see. Taking the first node in the world and aiming at it
	// blindly produced a false "RPC broken" verdict: the trace hit a blockout boulder standing in
	// front of the deposit, so Interact() resolved 'StaticMeshActor_...' and correctly harvested
	// nothing. The probe must prove a clear line of sight before it arms (KI-008).
	ALFResourceNode* Node = nullptr;
	FVector StandPoint = FVector::ZeroVector;
	int32 NodesConsidered = 0;
	int32 NodesOccluded = 0;
	FString FirstBlocker;
	FCollisionQueryParams LosParams(SCENE_QUERY_STAT(LFRpcProbeLos), false);
	LosParams.AddIgnoredActor(RemotePawn);

	// Ignore blockout scenery for this sight test. The basin's rocks, trees and ground slab are
	// spawned as plain AStaticMeshActor decoration purely to give the world a silhouette; they
	// are not gameplay occluders and have no bearing on whether a client's ServerInteract can
	// reach a deposit. Without this the probe reported the same decorative actor at 0cm for all
	// 26 deposits from every approach angle, which is unsatisfiable by moving the pawn and was
	// therefore a fault in the test rather than in the RPC path it is meant to exercise (KI-008).
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		LosParams.AddIgnoredActor(*It);
	}

	for (TActorIterator<ALFResourceNode> It(GetWorld()); It; ++It)
	{
		if (It->GetActorLocation().Z <= -1000.f)
		{
			continue; // node has fallen out of the world; unusable as a probe target
		}
		if (It->IsDepleted())
		{
			// A depleted node is hidden and collision-disabled until it respawns (ApplyDepletionState).
			// The sight trace below then hits nothing, and "no hit = clear path" accepted it, so the
			// probe aimed at empty air and every ServerInteract resolved 'none' (KI-033). Never pick
			// a node that cannot be harvested.
			continue;
		}
		++NodesConsidered;

		// Try several standpoints around the node rather than one fixed offset. The diagnostic
		// proved why: the single offset landed *inside* a blockout boulder (first blocker at
		// 0cm), so the trace began inside solid geometry and every deposit read as occluded.
		// Rotating the approach finds a genuinely clear line to the crystal.
		const FVector NodeLoc = It->GetActorLocation();
		for (int32 Step = 0; Step < 8; ++Step)
		{
			const float Angle = (2.f * PI * Step) / 8.f;
			const FVector Candidate = NodeLoc + FVector(FMath::Cos(Angle) * 170.f, FMath::Sin(Angle) * 170.f, 40.f);
			const FVector Eye = Candidate + FVector(0.f, 0.f, 60.f);

			FHitResult Hit;
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, NodeLoc, ECC_Visibility, LosParams);

			// Two acceptable outcomes: the trace reaches the node itself, or it reaches nothing
			// (a clear path). A deposit the camera can see may not block this channel at all, so
			// treating "no hit" as "occluded" wrongly rejected valid nodes. Only a *different*
			// actor in the way is a real obstruction.
			//
			// An earlier revision also gated on an overlap test at the eye point. That rejected
			// every standpoint for every node and reported "<none>" as the blocker, so the gate
			// itself was the fault; rotating the approach is sufficient on its own.
			if (!bHit || Hit.GetActor() == *It)
			{
				Node = *It;
				StandPoint = Candidate;
				break;
			}
			if (FirstBlocker.IsEmpty() && Hit.GetActor())
			{
				// Name the obstruction: without it, "everything is occluded" is unfalsifiable
				// and sends the investigation back to guessing.
				FirstBlocker = FString::Printf(TEXT("%s (%s) at %.0fcm"),
					*Hit.GetActor()->GetName(), *Hit.GetActor()->GetClass()->GetName(), Hit.Distance);
			}
		}

		if (Node)
		{
			break; // first node with a workable approach wins
		}
		++NodesOccluded;
	}
	if (!Node)
	{
		++RpcProbeFailed;
		UE_LOG(LogLFGameplay, Warning,
			TEXT("LFAutoTest SERVER: RPC probe skipped - no resource node has clear line of sight (%d considered, %d occluded). First blocker: %s"),
			NodesConsidered, NodesOccluded, FirstBlocker.IsEmpty() ? TEXT("<none>") : *FirstBlocker);
		return;
	}

	// Place the client's pawn in range, then aim its controller straight at the node so the
	// client-side trace in Interact() hits the node and the RPC is actually sent.
	RemotePawn->SetActorLocation(StandPoint, false, nullptr, ETeleportType::TeleportPhysics);
	// Aim from the EYE point, not the pawn's feet. TraceInteractTarget starts at
	// GetActorEyesViewPoint() = pawn location + BaseEyeHeight (64 cm on a character), so a
	// direction computed from the actor origin rises one eye height above the node at the 170 cm
	// probe range and the trace resolves 'none' on smaller deposits. That is the intermittent
	// "ServerInteract resolved 'none'" failure at a valid standpoint (KI-027 family).
	FVector AimEyeLocation = StandPoint;
	FRotator AimEyeRotation = FRotator::ZeroRotator;
	RemotePawn->GetActorEyesViewPoint(AimEyeLocation, AimEyeRotation);
	const FRotator Aim = (Node->GetActorLocation() - AimEyeLocation).Rotation();
	RemotePC->SetControlRotation(Aim);

	// TraceInteractTarget() prefers the camera when it is active and falls back to the pawn's eye
	// view otherwise, but the decisive input is the *actor* rotation: orienting only the controller
	// left the pawn facing its old direction, so the client's trace missed the node and the RPC
	// never carried a valid target. Rotate the pawn as well (KI-008).
	RemotePawn->SetActorRotation(Aim);

	RpcProbeBaseline = ServerHarvests;
	RpcProbeAimPoint = Node->GetActorLocation();
	bRpcProbeActive = true;
	ProbeTargetNode = Node;
	ProbeController = RemotePC;

	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: RPC probe armed for pawn '%s' aimed at node at %s (baseline harvests %d)."),
		*RemotePawn->GetName(), *Node->GetActorLocation().ToCompactString(), RpcProbeBaseline);

	// The harvest is picked up by CheckRpcProbeHarvest each tick; this timer is only the failure
	// deadline, raised from 12 s so a loaded machine has time to run the client's shots (KI-027).
	GetWorldTimerManager().SetTimer(RpcProbeTimer, this, &ALFAutoTestReporter::FailRpcProbeIfNoHarvest, 30.f, false);
}

void ALFAutoTestReporter::KeepProbeAimed()
{
	// A single aim at arm time goes stale immediately: the pawn is teleported ~40cm above the
	// ground and falls, so a rotation computed for the airborne position ends up pointing over
	// the node. Re-aim every tick from the pawn's *current* location for as long as the probe is
	// live, so the client's trace and the server's re-trace both look at the node (KI-008).
	if (!HasAuthority() || !bRpcProbeActive)
	{
		return;
	}

	AActor* Node = ProbeTargetNode.Get();
	APlayerController* PC = ProbeController.Get();
	if (!Node || !PC)
	{
		return;
	}

	ALivingFrontierCharacter* Pawn = Cast<ALivingFrontierCharacter>(PC->GetPawn());
	if (!Pawn)
	{
		return;
	}

	// Match the trace origin (the eyes) as in ArmRpcProbe: aiming from the feet overshoots.
	FVector AimEyeLocation;
	FRotator AimEyeRotation;
	Pawn->GetActorEyesViewPoint(AimEyeLocation, AimEyeRotation);
	const FRotator Aim = (Node->GetActorLocation() - AimEyeLocation).Rotation();
	PC->SetControlRotation(Aim);
	Pawn->SetActorRotation(Aim);
}

void ALFAutoTestReporter::CheckRpcProbeHarvest()
{
	// Poll every server tick: the probe used to be judged only by its deadline timer, so a machine
	// under load (a concurrent cook) could reach the deadline before a slow client's shots and the
	// downstream RPCs had all arrived - a test timeout, not a broken wire (KI-027 family).
	if (!HasAuthority() || !bRpcProbeActive)
	{
		return;
	}
	if (ServerHarvests > RpcProbeBaseline)
	{
		SettleRpcProbe(true);
	}
}

void ALFAutoTestReporter::SettleRpcProbe(bool bHarvestArrived)
{
	if (!bRpcProbeActive)
	{
		return;
	}

	if (bHarvestArrived)
	{
		++RpcProbePassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: RPC probe PASS - a client-originated ServerInteract produced an authoritative harvest (%d -> %d)."),
			RpcProbeBaseline, ServerHarvests);
	}
	else
	{
		++RpcProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: RPC PROBE FAILED - no authoritative harvest arrived after a client fired Interact() (harvests stayed %d)."),
			RpcProbeBaseline);
	}

	bRpcProbeActive = false;

	// Only chain the demolition probe after the harvest probe has genuinely succeeded: a client
	// that never got the interact RPC through will not get the demolish RPC through either, and
	// reporting two failures for one broken wire would double-count the same fault.
	if (bHarvestArrived)
	{
		ArmDemolishProbe(ProbeController.Get());
	}
}

void ALFAutoTestReporter::FailRpcProbeIfNoHarvest()
{
	if (!HasAuthority() || !bRpcProbeActive)
	{
		return;
	}
	SettleRpcProbe(ServerHarvests > RpcProbeBaseline);
}

void ALFAutoTestReporter::ArmDemolishProbe(APlayerController* RemotePC)
{
	if (!HasAuthority() || bDemolishProbeActive || DemolishProbePassed || DemolishProbeFailed)
	{
		return;
	}

	ALivingFrontierCharacter* RemotePawn = RemotePC ? Cast<ALivingFrontierCharacter>(RemotePC->GetPawn()) : nullptr;
	if (!RemotePawn)
	{
		++DemolishProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DEMOLISH PROBE FAILED - no remote pawn to arm it with."));
		return;
	}

	// The pawn is still facing the node after the harvest probe, so behind it is clear ground.
	FVector Forward = RemotePawn->GetActorForwardVector();
	Forward.Z = 0.f;
	if (!Forward.Normalize())
	{
		Forward = FVector::ForwardVector;
	}
	const FVector Site = RemotePawn->GetActorLocation() - Forward * 220.f;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALFStructure* Probe = GetWorld()->SpawnActor<ALFStructure>(
		ALFStructure::StaticClass(), Site, FRotator::ZeroRotator, Params);
	if (!Probe)
	{
		++DemolishProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DEMOLISH PROBE FAILED - could not spawn the probe structure."));
		return;
	}

	// Owned by the remote client's character id, so the client's own owner id passes the
	// production permission gate when its ServerDemolish arrives.
	const FString Name = RemotePawn->GetPlayerState() ? RemotePawn->GetPlayerState()->GetPlayerName() : RemotePawn->GetName();
	const FString OwnerId = ULFPersistenceComponent::MakeCharacterId(Name);
	Probe->RestoreOwnership(OwnerId, Name, TEXT("demolish_wire_probe"));
	// Registered with the settlement so a successful demolition also takes the count back down.
	if (ALFSettlementRegistry* Registry = ALFSettlementRegistry::GetOrCreate(GetWorld()))
	{
		Registry->RegisterStructure(Probe, OwnerId, Name);
	}

	DemolishProbeTarget = Probe;
	DemolishProbeController = RemotePC;
	// The client aims its own controller at this point every tick while the probe is live (see the
	// client tick); the server's KeepDemolishProbeAimed keeps it fresh as well.
	DemolishProbeAimPoint = Probe->GetActorLocation() + FVector(0.f, 0.f, 150.f);
	bDemolishProbeActive = true;
	DemolishProbeShots = 0;
	DemolishProbeFireTimer = 0.f;
	KeepDemolishProbeAimed();

	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: demolish probe armed for pawn '%s': probe structure '%s' at %s owned by '%s'."),
		*RemotePawn->GetName(), *Probe->GetStructureId(), *Site.ToCompactString(), *OwnerId);

	// The client fires about every 1.5 s; CheckDemolishProbeRemoval settles the moment the
	// structure is gone, so this timer is only the failure deadline for a slow client (KI-027).
	GetWorldTimerManager().SetTimer(DemolishProbeTimer, this, &ALFAutoTestReporter::FailDemolishProbeIfNoRemoval, 30.f, false);
}

void ALFAutoTestReporter::KeepDemolishProbeAimed()
{
	if (!HasAuthority() || !bDemolishProbeActive)
	{
		return;
	}

	AActor* Target = DemolishProbeTarget.Get();
	APlayerController* PC = DemolishProbeController.Get();
	if (!Target || !PC)
	{
		return;
	}

	ALivingFrontierCharacter* Pawn = Cast<ALivingFrontierCharacter>(PC->GetPawn());
	if (!Pawn)
	{
		return;
	}

	// Aim at the body of the structure, not its ground origin: the cube is 300 cm tall above the
	// actor's origin, and aiming at the origin sends the trace into the ground short of the box.
	const FVector AimPoint = Target->GetActorLocation() + FVector(0.f, 0.f, 150.f);
	DemolishProbeAimPoint = AimPoint;
	const FRotator Aim = (AimPoint - Pawn->GetActorLocation()).Rotation();
	PC->SetControlRotation(Aim);
	Pawn->SetActorRotation(Aim);
}

void ALFAutoTestReporter::CheckDemolishProbeRemoval()
{
	// Poll every server tick and settle the moment the structure is gone, instead of waiting for
	// the deadline timer to notice. Under load the timer could arrive before a slow client's
	// shots did, failing a probe whose RPC had in fact worked (KI-027).
	if (!HasAuthority() || !bDemolishProbeActive)
	{
		return;
	}
	if (!IsValid(DemolishProbeTarget.Get()))
	{
		SettleDemolishProbe(true);
	}
}

void ALFAutoTestReporter::SettleDemolishProbe(bool bPassed)
{
	if (!bDemolishProbeActive)
	{
		return;
	}

	if (bPassed)
	{
		++DemolishProbePassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: demolish probe PASS - a client-originated ServerDemolish destroyed the probe structure."));
	}
	else
	{
		++DemolishProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: DEMOLISH PROBE FAILED - probe structure still standing after a client fired DemolishStructure()."));
		// Never leak the probe into the saved world on failure; remove it through the same
		// production gate so the settlement count stays consistent.
		if (ALFStructure* Probe = Cast<ALFStructure>(DemolishProbeTarget.Get()))
		{
			if (!Probe->Demolish(Probe->GetOwnerId()))
			{
				Probe->Destroy();
			}
		}
	}

	bDemolishProbeActive = false;
	GetWorldTimerManager().ClearTimer(DemolishProbeTimer);

	// The wire probes have finished, so the pawns are free for the end-to-end trade check.
	GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::ArmTradeSelfCheck, 2.f, false);
}

void ALFAutoTestReporter::FailDemolishProbeIfNoRemoval()
{
	if (!HasAuthority() || !bDemolishProbeActive)
	{
		return;
	}
	SettleDemolishProbe(!IsValid(DemolishProbeTarget.Get()));
}

void ALFAutoTestReporter::ArmTradeSelfCheck()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	// KI-048: the discovery self-check pays credits (+40 per new site, completion bonuses). If it
	// runs while this trade check is armed (seen in the T-219 controlled auth-delay test: the
	// host's delayed persistence load pushed discovery check B past the trade arm), the partner's
	// credit delta is no longer +1 and the trade check fails falsely. Wait, bounded, until the
	// discovery self-check has settled, then snapshot the balances.
	if (!bDiscoverySelfCheckSettled && TradeDiscoveryWaitRetries < 150)
	{
		++TradeDiscoveryWaitRetries;
		GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::ArmTradeSelfCheck, 1.f, false);
		return;
	}
	TradeDiscoveryWaitRetries = 0;

	ALFTradeSession* Session = ALFTradeSession::Get(GetWorld());
	if (!Session)
	{
		++TradeChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CHECK FAILED - no trade session broker was spawned."));
		return;
	}

	// Two players whose persistence is ready and whose backend accounts are distinct.
	TArray<ALivingFrontierCharacter*> Ready;
	TArray<FString> SeenAccounts;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		ALivingFrontierCharacter* Candidate = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
		ULFPersistenceComponent* Persistence = Candidate ? Candidate->GetPersistence() : nullptr;
		if (!Persistence || Persistence->GetState() != ELFPersistenceState::Ready)
		{
			continue;
		}
		const FString Account = Persistence->GetAccountUserId();
		if (Account.IsEmpty() || SeenAccounts.Contains(Account))
		{
			continue;
		}
		SeenAccounts.Add(Account);
		Ready.Add(Candidate);
	}
	if (Ready.Num() >= 2)
	{
		// A newly joined character's first save is debounced (about 2 s after its load). A trade
		// offer names both character ids, so the backend rejects it with character_not_found until
		// both rows exist. Since the demolish probe now settles early (KI-027), the trade check
		// can start inside that window - wait for a stored sequence instead of failing the race.
		Ready.RemoveAll([](ALivingFrontierCharacter* Candidate)
		{
			const ULFPersistenceComponent* Persistence = Candidate ? Candidate->GetPersistence() : nullptr;
			return !Persistence || Persistence->GetLastStoredSequence() < 1;
		});
	}
	if (Ready.Num() < 2)
	{
		// KI-042: large client counts can take over a minute to join and settle their first save.
		// A 20 s cap expired with zero ready/saved players in a 15-client run, failing the trade
		// gate even though all clients replicated. Wait up to 150 s for two ready persisted players.
		if (TradeArmRetries < 150)
		{
			++TradeArmRetries;
			GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::ArmTradeSelfCheck, 1.f, false);
			return;
		}
		++TradeChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CHECK FAILED - need two connected players with ready, saved persistence (found %d)."), Ready.Num());
		return;
	}
	TradeArmRetries = 0;

	ALivingFrontierCharacter* Offerer = nullptr;
	for (ALivingFrontierCharacter* Candidate : Ready)
	{
		if (Candidate->GetCredits() >= 1)
		{
			Offerer = Candidate;
			break;
		}
	}
	if (!Offerer)
	{
		++TradeChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CHECK FAILED - no connected player holds a credit to offer."));
		return;
	}
	ALivingFrontierCharacter* Partner = nullptr;
	for (ALivingFrontierCharacter* Candidate : Ready)
	{
		if (Candidate != Offerer)
		{
			Partner = Candidate;
			break;
		}
	}

	TradeOffererComponent = Offerer->GetPersistence();
	TradePartnerComponent = Partner->GetPersistence();
	// KI-040: settle any mission rewards that are already eligible for either party before
	// snapshotting credits. Otherwise a First Light (+25) that lands during the trade window
	// looks like trade profit and fails the exact +1 partner delta even though the trade is right.
	ULFMissionComponent* OffererMissions = Offerer->GetMissions();
	ULFMissionComponent* PartnerMissions = Partner->GetMissions();
	if (OffererMissions)
	{
		OffererMissions->EvaluateNow();
		OffererMissions->SetComponentTickEnabled(false);
	}
	if (PartnerMissions)
	{
		PartnerMissions->EvaluateNow();
		PartnerMissions->SetComponentTickEnabled(false);
	}
	TradeCreditsOffererBefore = Offerer->GetCredits();
	TradeCreditsPartnerBefore = Partner->GetCredits();

	// The broker picks the nearest other ready player, so stand the partner right next to the
	// offerer rather than depending on where the earlier probes left them.
	Partner->SetActorLocation(Offerer->GetActorLocation() + FVector(150.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);

	// Move every other ready player away from the offerer. Now that spawns are no longer thrown
	// sky-high, both clients can stand within 150cm of the offerer; the broker's nearest-player
	// rule would then pick someone other than our chosen partner, and the accept would be refused
	// as "only the named trading partner can accept this offer" (seen 2026-12-27).
	for (ALivingFrontierCharacter* Other : Ready)
	{
		if (Other && Other != Offerer && Other != Partner)
		{
			Other->SetActorLocation(Offerer->GetActorLocation() + FVector(20000.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	TradeCheckPhase = 1;
	TradeCheckPolls = 0;
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade check armed - offerer '%s' (%d credits) offers 1 to partner '%s' (%d credits)."),
		*Offerer->GetName(), TradeCreditsOffererBefore, *Partner->GetName(), TradeCreditsPartnerBefore);

	// Name the partner explicitly: the broker's nearest-player rule can pick the other client
	// while a freshly joined pawn's own ServerMove is reverting the probe's teleport (seen
	// 2026-12-28: partner 202B, broker picked FC43, accept then refused as not the named partner).
	Session->HandleOfferRequest(TradeOffererComponent.Get(), 1, 0, Partner);

	GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::PollTradeSelfCheck, 0.5f, false);
}

// A fixed marker, not a generated one: the server compares the published line against this exact
// string, so a match cannot be produced by coincidence or by a line the server itself wrote.
const TCHAR* ALFAutoTestReporter::ChatProbeMarker = TEXT("lf-chat-probe-marker");
const TCHAR* ALFAutoTestReporter::PrivateChatProbeMarker = TEXT("lf-pm-probe-marker");

void ALFAutoTestReporter::ArmChatWireProbe()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld());
	APlayerController* PC = ProbeController.Get();
	ALivingFrontierCharacter* ClientPawn = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
	if (!Relay || !ClientPawn)
	{
		++ChatWireProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: CHAT WIRE PROBE FAILED - no relay or no remote client when arming."));
		return;
	}

	// Refusals first, then the baseline: the refusal check deliberately publishes one line (the
	// newline-collapse case), so recording the baseline before it would count that line as the
	// client's and make the wire probe pass on the server's own message.
	RunChatRefusalSelfCheck();

	// Record the baseline so the pass condition is "a NEW line appeared with the marker under the
	// client's name", not "some line with the marker exists".
	ChatWireBaselineCount = Relay->AcceptedCount;
	ChatWirePolls = 0;
	ChatProbeTarget.Reset();
	ChatWireStep = 1;

	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: chat wire probe armed - waiting for client '%s' to say the marker over the wire."),
		*PC->GetName());

	GetWorldTimerManager().SetTimer(ChatCheckTimer, this, &ALFAutoTestReporter::PollChatWireProbe, 0.5f, false);
}

void ALFAutoTestReporter::PollChatWireProbe()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld());
	if (!Relay)
	{
		++ChatWireProbeFailed;
		return;
	}

	// Private-message leg: ChatWireStep 2 asks the remote client to whisper the marker to the
	// host. SubmitPrivate resolves the name on the server and delivers through the host
	// controller's ClientPrivateMessage RPC; the host widget records the line locally.
	if (ChatWireStep == 2)
	{
		bool bPrivateFound = false;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			ALFPlayerController* HostPC = Cast<ALFPlayerController>(It->Get());
			if (HostPC && HostPC != ProbeController.Get() && HostPC->HasPrivateLineContaining(PrivateChatProbeMarker))
			{
				bPrivateFound = true;
				break;
			}
		}
		if (bPrivateFound)
		{
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: private message wire probe PASS - a client-originated ServerWhisper reached the host chat transcript with marker '%s'."), PrivateChatProbeMarker);
			ChatWireStep = 0;
			ChatProbeTarget.Reset();
			GetWorldTimerManager().SetTimer(SprintCheckTimer, this, &ALFAutoTestReporter::ArmSprintWireProbe, 1.5f, false);
			return;
		}
		if (++ChatWirePolls > 30)
		{
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: PRIVATE MESSAGE WIRE PROBE FAILED - no client-originated private message reached the host chat transcript."));
			ChatWireStep = 0;
			ChatProbeTarget.Reset();
			GetWorldTimerManager().SetTimer(SprintCheckTimer, this, &ALFAutoTestReporter::ArmSprintWireProbe, 1.5f, false);
			return;
		}
		GetWorldTimerManager().SetTimer(ChatCheckTimer, this, &ALFAutoTestReporter::PollChatWireProbe, 0.5f, false);
		return;
	}

	// Pass: the relay published a line beyond the baseline, carrying the marker, authored by the
	// remote client. The relay sets Speaker from the sender's own PlayerState, so a matching
	// speaker is proof the RPC carried the client's identity rather than a name it invented.
	if (Relay->AcceptedCount > ChatWireBaselineCount)
	{
		ALivingFrontierCharacter* ClientPawn = nullptr;
		if (APlayerController* PC = ProbeController.Get())
		{
			ClientPawn = Cast<ALivingFrontierCharacter>(PC->GetPawn());
		}
		const FString ExpectedSpeaker = ClientPawn ? ClientPawn->GetName() : FString();

		bool bFound = false;
		for (const FLFChatLine& Line : Relay->Lines)
		{
			if (Line.Seq > ChatWireBaselineCount && Line.Text == ChatProbeMarker)
			{
				bFound = true;
				++ChatWireProbePassed;
				UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: chat wire probe PASS - a client-originated ServerSay published '%s' from '%s' (seq %d)."),
					*Line.Text, *Line.Speaker, Line.Seq);
				break;
			}
		}

		if (!bFound)
		{
			// A new line arrived but it was not the marker: report it rather than passing on any
			// line, so a broken probe cannot look healthy because of unrelated chat.
			++ChatWireProbeFailed;
			const FLFChatLine& Last = Relay->Lines.Last();
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: CHAT WIRE PROBE FAILED - a line arrived but it was not the marker (text '%s', expected '%s')."),
				*Last.Text, ChatProbeMarker);
		}

		if (bFound)
		{
			APlayerController* HostPC = nullptr;
			for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
			{
				APlayerController* Candidate = It->Get();
				if (Candidate && Candidate != ProbeController.Get() && Candidate->GetPawn())
				{
					HostPC = Candidate;
					break;
				}
			}
			if (HostPC)
			{
				FString HostName = HostPC->PlayerState ? HostPC->PlayerState->GetPlayerName() : FString();
				if (HostName.IsEmpty())
				{
					HostName = HostPC->GetPawn()->GetName();
				}
				ChatProbeTarget = HostName;
				ChatWirePolls = 0;
				ChatWireStep = 2;
				UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: private message wire probe armed - waiting for the remote client to whisper the marker to host '%s'."), *HostName);
				GetWorldTimerManager().SetTimer(ChatCheckTimer, this, &ALFAutoTestReporter::PollChatWireProbe, 0.5f, false);
				return;
			}
			++ChatWireProbeFailed;
			ChatWireStep = 0;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: PRIVATE MESSAGE WIRE PROBE FAILED - no host player was available after the public chat probe."));
			GetWorldTimerManager().SetTimer(SprintCheckTimer, this, &ALFAutoTestReporter::ArmSprintWireProbe, 1.5f, false);
			return;
		}

		ChatWireStep = 0;
		// Chain the sprint probe after the chat probe settles: it needs the same remote client.
		GetWorldTimerManager().SetTimer(SprintCheckTimer, this, &ALFAutoTestReporter::ArmSprintWireProbe, 1.5f, false);
		return;
	}

	if (++ChatWirePolls > 30)
	{
		++ChatWireProbeFailed;
		ChatWireStep = 0;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: CHAT WIRE PROBE FAILED - no client-originated line reached the relay (accepted %d, baseline %d, refusals %d)."),
			Relay->AcceptedCount, ChatWireBaselineCount, Relay->RefusedCount);
		return;
	}

	GetWorldTimerManager().SetTimer(ChatCheckTimer, this, &ALFAutoTestReporter::PollChatWireProbe, 0.5f, false);
}

void ALFAutoTestReporter::ArmSprintWireProbe()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	APlayerController* PC = ProbeController.Get();
	ALivingFrontierCharacter* ClientPawn = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
	UCharacterMovementComponent* Move = ClientPawn ? ClientPawn->GetCharacterMovement() : nullptr;
	if (!Move)
	{
		++SprintWireProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: SPRINT WIRE PROBE FAILED - no remote client pawn when arming."));
		return;
	}

	SprintWalkSpeedBaseline = Move->MaxWalkSpeed;
	SprintWirePolls = 0;
	SprintWireStep = 1;
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: sprint wire probe armed - waiting for remote client's RequestSprint(true); server MaxWalkSpeed baseline %.0f."),
		SprintWalkSpeedBaseline);

	GetWorldTimerManager().SetTimer(SprintCheckTimer, this, &ALFAutoTestReporter::PollSprintWireProbe, 0.5f, false);
}

void ALFAutoTestReporter::PollSprintWireProbe()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	APlayerController* PC = ProbeController.Get();
	ALivingFrontierCharacter* ClientPawn = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
	UCharacterMovementComponent* Move = ClientPawn ? ClientPawn->GetCharacterMovement() : nullptr;
	if (!Move)
	{
		++SprintWireProbeFailed;
		return;
	}

	if (SprintWireStep == 1)
	{
		// Pass condition: the SERVER'S OWN copy of the remote pawn left walk speed for sprint speed.
		// Before the fix the server copy never saw the client's sprint at all, so this stayed 600.
		if (Move->MaxWalkSpeed > SprintWalkSpeedBaseline + 100.f)
		{
			++SprintWireProbePassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: sprint wire probe PASS - a client-originated ServerSetSprinting moved server MaxWalkSpeed %.0f -> %.0f."),
				SprintWalkSpeedBaseline, Move->MaxWalkSpeed);
			// Ask the client to stop, and confirm the server returns to walk speed.
			SprintWireStep = 2;
			SprintWirePolls = 0;
			GetWorldTimerManager().SetTimer(SprintCheckTimer, this, &ALFAutoTestReporter::PollSprintWireProbe, 0.5f, false);
			return;
		}
		if (++SprintWirePolls > 30)
		{
			++SprintWireProbeFailed;
			SprintWireStep = 0;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: SPRINT WIRE PROBE FAILED - server MaxWalkSpeed stayed %.0f (baseline %.0f) after the client requested sprint."),
				Move->MaxWalkSpeed, SprintWalkSpeedBaseline);
			return;
		}
	}
	else if (SprintWireStep == 2)
	{
		if (Move->MaxWalkSpeed <= SprintWalkSpeedBaseline + 1.f)
		{
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: sprint wire probe stop confirmed - server MaxWalkSpeed back to %.0f."),
				Move->MaxWalkSpeed);
			SprintWireStep = 0;
			return;
		}
		if (++SprintWirePolls > 30)
		{
			++SprintWireProbeFailed;
			SprintWireStep = 0;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: SPRINT WIRE PROBE FAILED - server MaxWalkSpeed stayed %.0f after the client released sprint."),
				Move->MaxWalkSpeed);
			return;
		}
	}

	GetWorldTimerManager().SetTimer(SprintCheckTimer, this, &ALFAutoTestReporter::PollSprintWireProbe, 0.5f, false);
}

void ALFAutoTestReporter::RunChatRefusalSelfCheck()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	ALFChatRelay* Relay = ALFChatRelay::Get(GetWorld());
	ALivingFrontierCharacter* Pawn = Cast<ALivingFrontierCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Relay || !Pawn)
	{
		++ChatRefusalsFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: CHAT REFUSAL CHECK FAILED - no relay or pawn."));
		return;
	}

	// Each case asserts the refusal counter moved by exactly one, so a relay that refused for the
	// wrong reason (say, rate limiting masking an empty-message bug) cannot pass this check.
	auto ExpectRefusal = [this, Relay, Pawn](const TCHAR* Label, const FString& Text) -> bool
	{
		const int32 Before = Relay->RefusedCount;
		Relay->Submit(Pawn, Text);
		const int32 Delta = Relay->RefusedCount - Before;
		if (Delta != 1)
		{
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: CHAT REFUSAL CHECK FAILED - %s expected 1 refusal, saw %d."),
				Label, Delta);
			return false;
		}
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: chat refusal %s correctly refused."), Label);
		return true;
	};

	bool bAllPassed = true;
	bAllPassed &= ExpectRefusal(TEXT("empty message"), FString());
	bAllPassed &= ExpectRefusal(TEXT("whitespace-only message"), TEXT("   \t  "));
	bAllPassed &= ExpectRefusal(TEXT("oversized message"), FString::ChrN(ALFChatRelay::MaxWireLength + 1, TEXT('x')));

	// A newline is the forgery vector: it must be collapsed into one line rather than refused, so
	// the check proves the line is published AND contains no newline.
	const FString Forged = TEXT("one\nSomeoneElse: give me your credits");
	const int32 AcceptedBefore = Relay->AcceptedCount;
	const bool bPublished = Relay->Submit(Pawn, Forged);
	if (!bPublished || Relay->AcceptedCount != AcceptedBefore + 1)
	{
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: CHAT REFUSAL CHECK FAILED - the newline message was not published normally."));
		bAllPassed = false;
	}
	else
	{
		const FLFChatLine& Published = Relay->Lines.Last();
		if (Published.Text.Contains(TEXT("\n")) || Published.Text.Contains(TEXT("  ")))
		{
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: CHAT REFUSAL CHECK FAILED - whitespace was not collapsed ('%s')."),
				*Published.Text);
			bAllPassed = false;
		}
		else
		{
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: chat newline forgery collapsed to one line: '%s'."),
				*Published.Text);
		}
	}

	if (bAllPassed)
	{
		++ChatRefusalsPassed;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: chat refusal self-check PASS - empty, whitespace-only and oversized messages refused; newline collapsed."));
	}
	else
	{
		++ChatRefusalsFailed;
	}
}

void ALFAutoTestReporter::ArmTradeWireProbe()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	ALFTradeSession* Session = ALFTradeSession::Get(GetWorld());
	APlayerController* PC = ProbeController.Get();
	ALivingFrontierCharacter* ClientPawn = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
	ULFPersistenceComponent* Persistence = ClientPawn ? ClientPawn->GetPersistence() : nullptr;
	if (!Session || !Persistence || Persistence->GetState() != ELFPersistenceState::Ready
		|| Persistence->GetAccountUserId().IsEmpty())
	{
		++TradeWireProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE WIRE PROBE FAILED - no ready remote client to arm it with."));
		return;
	}

	// The broker offers to the nearest other ready player, so there must be one in reach. The
	// end-to-end trade check may have moved the other players away (it teleports them 20,000 cm
	// from the offerer), so pull any other ready player back next to the armed client first.
	if (!ALFTradeSession::FindNearbyCounterparty(GetWorld(), ClientPawn, 2500.f))
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* Other = It->Get();
			ALivingFrontierCharacter* Candidate = Other ? Cast<ALivingFrontierCharacter>(Other->GetPawn()) : nullptr;
			ULFPersistenceComponent* CandidateComp = Candidate ? Candidate->GetPersistence() : nullptr;
			if (Candidate && Candidate != ClientPawn && CandidateComp
				&& CandidateComp->GetState() == ELFPersistenceState::Ready && !CandidateComp->GetAccountUserId().IsEmpty())
			{
				Candidate->SetActorLocation(ClientPawn->GetActorLocation() + FVector(150.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
				break;
			}
		}
	}
	if (!ALFTradeSession::FindNearbyCounterparty(GetWorld(), ClientPawn, 2500.f))
	{
		++TradeWireProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE WIRE PROBE FAILED - no ready counterparty near the remote client."));
		return;
	}

	TradeWireClientComponent = Persistence;
	TradeWireProbePolls = 0;
	bTradeWireProbeActive = true;
	TradeWireStep = 1; // the client fires ServerRequestTrade
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade wire probe armed for client pawn '%s' - waiting for its ServerRequestTrade RPC."),
		*ClientPawn->GetName());
	GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::PollTradeWireProbe, 0.5f, false);
}

namespace
{
	/** The display name the broker records for a character, matching its own helper. */
	FString ReporterCharacterName(const ALivingFrontierCharacter* Character)
	{
		if (!Character)
		{
			return FString();
		}
		const APlayerState* State = Character->GetPlayerState();
		return State ? State->GetPlayerName() : Character->GetName();
	}
}

void ALFAutoTestReporter::ArmTradeAcceptWireProbe()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	ALFTradeSession* Session = ALFTradeSession::Get(GetWorld());
	APlayerController* PC = ProbeController.Get();
	ALivingFrontierCharacter* ClientPawn = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
	ULFPersistenceComponent* ClientComp = ClientPawn ? ClientPawn->GetPersistence() : nullptr;
	if (!Session || !ClientComp || ClientComp->GetState() != ELFPersistenceState::Ready)
	{
		++TradeAcceptWireProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE ACCEPT WIRE PROBE FAILED - no ready remote client."));
		return;
	}

	// Raise the offer from a different funded player so this client is the counterparty.
	ALivingFrontierCharacter* Offerer = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Other = It->Get();
		ALivingFrontierCharacter* Candidate = Other ? Cast<ALivingFrontierCharacter>(Other->GetPawn()) : nullptr;
		ULFPersistenceComponent* CandidateComp = Candidate ? Candidate->GetPersistence() : nullptr;
		if (!Candidate || Candidate == ClientPawn || !CandidateComp
			|| CandidateComp->GetState() != ELFPersistenceState::Ready
			|| CandidateComp->GetAccountUserId().IsEmpty() || Candidate->GetCredits() < 1)
		{
			continue;
		}
		Offerer = Candidate;
		break;
	}
	if (!Offerer)
	{
		++TradeAcceptWireProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE ACCEPT WIRE PROBE FAILED - no other funded player to raise the offer."));
		return;
	}

	TradeWireOffererComponent = Offerer->GetPersistence();
	// Stand the client next to the offerer so the broker's nearest-player rule picks it.
	ClientPawn->SetActorLocation(Offerer->GetActorLocation() + FVector(150.f, 0.f, 0.f),
		false, nullptr, ETeleportType::TeleportPhysics);

	TradeAcceptWirePhase = 0;
	TradeAcceptWirePolls = 0;
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade accept wire probe armed - offering 1 credit from '%s' so client '%s' can accept it."),
		*ReporterCharacterName(Offerer), *ReporterCharacterName(ClientPawn));
	Session->HandleOfferRequest(TradeWireOffererComponent.Get(), 1, 0, ClientPawn);
	GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::PollTradeAcceptWireProbe, 0.5f, false);
}

void ALFAutoTestReporter::PollTradeAcceptWireProbe()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	ALFTradeSession* Session = ALFTradeSession::Get(GetWorld());
	if (!Session)
	{
		++TradeAcceptWireProbeFailed;
		return;
	}
	++TradeAcceptWirePolls;

	if (TradeAcceptWirePhase == 0)
	{
		if (Session->bTradePending)
		{
			APlayerController* PC = ProbeController.Get();
			ALivingFrontierCharacter* ClientPawn = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
			const FString ClientName = ReporterCharacterName(ClientPawn);
			if (!ClientPawn || Session->PartnerName != ClientName)
			{
				++TradeAcceptWireProbeFailed;
				UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE ACCEPT WIRE PROBE FAILED - the offer went to '%s', not the armed client '%s'."),
					*Session->PartnerName, *ClientName);
				TradeWireStep = 0;
				if (ULFPersistenceComponent* OffererComp = TradeWireOffererComponent.Get())
				{
					Session->HandleCancelRequest(OffererComp);
				}
				return;
			}
			TradeAcceptWirePhase = 1;
			TradeAcceptWirePolls = 0;
			TradeWireStep = 2; // the client fires ServerAcceptTrade
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade accept wire probe - offer is pending to '%s'; the client now fires ServerAcceptTrade."),
				*ClientName);
		}
		else if (TradeAcceptWirePolls > 20)
		{
			++TradeAcceptWireProbeFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE ACCEPT WIRE PROBE FAILED - offer never became pending: %s"), *Session->TradeMessage);
			return;
		}
	}
	else if (TradeAcceptWirePhase == 1)
	{
		if (Session->TradeStatus == TEXT("accepted"))
		{
			++TradeAcceptWireProbePassed;
			TradeAcceptWirePhase = 0;
			TradeWireStep = 0;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade accept wire probe PASS - a client-originated ServerAcceptTrade settled the offer."));
			GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::ArmTradeCancelWireProbe, 2.f, false);
			return;
		}
		if (TradeAcceptWirePolls > 30)
		{
			++TradeAcceptWireProbeFailed;
			TradeWireStep = 0;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE ACCEPT WIRE PROBE FAILED - status '%s': %s"),
				*Session->TradeStatus, *Session->TradeMessage);
			return;
		}
	}

	GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::PollTradeAcceptWireProbe, 0.5f, false);
}

void ALFAutoTestReporter::ArmTradeCancelWireProbe()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	ALFTradeSession* Session = ALFTradeSession::Get(GetWorld());
	APlayerController* PC = ProbeController.Get();
	ALivingFrontierCharacter* ClientPawn = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
	ULFPersistenceComponent* ClientComp = ClientPawn ? ClientPawn->GetPersistence() : nullptr;
	if (!Session || !ClientComp || ClientComp->GetState() != ELFPersistenceState::Ready)
	{
		++TradeCancelWireProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CANCEL WIRE PROBE FAILED - no ready remote client."));
		return;
	}

	ALivingFrontierCharacter* Offerer = nullptr;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Other = It->Get();
		ALivingFrontierCharacter* Candidate = Other ? Cast<ALivingFrontierCharacter>(Other->GetPawn()) : nullptr;
		ULFPersistenceComponent* CandidateComp = Candidate ? Candidate->GetPersistence() : nullptr;
		if (!Candidate || Candidate == ClientPawn || !CandidateComp
			|| CandidateComp->GetState() != ELFPersistenceState::Ready
			|| CandidateComp->GetAccountUserId().IsEmpty() || Candidate->GetCredits() < 1)
		{
			continue;
		}
		Offerer = Candidate;
		break;
	}
	if (!Offerer)
	{
		++TradeCancelWireProbeFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CANCEL WIRE PROBE FAILED - no other funded player to raise the offer."));
		return;
	}

	TradeWireOffererComponent = Offerer->GetPersistence();
	ClientPawn->SetActorLocation(Offerer->GetActorLocation() + FVector(150.f, 0.f, 0.f),
		false, nullptr, ETeleportType::TeleportPhysics);

	TradeCancelWirePhase = 0;
	TradeCancelWirePolls = 0;
	UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade cancel wire probe armed - offering 1 credit from '%s' so client '%s' can cancel it."),
		*ReporterCharacterName(Offerer), *ReporterCharacterName(ClientPawn));
	Session->HandleOfferRequest(TradeWireOffererComponent.Get(), 1, 0, ClientPawn);
	GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::PollTradeCancelWireProbe, 0.5f, false);
}

void ALFAutoTestReporter::PollTradeCancelWireProbe()
{
	if (!HasAuthority() || !GetWorld())
	{
		return;
	}

	ALFTradeSession* Session = ALFTradeSession::Get(GetWorld());
	if (!Session)
	{
		++TradeCancelWireProbeFailed;
		return;
	}
	++TradeCancelWirePolls;

	if (TradeCancelWirePhase == 0)
	{
		if (Session->bTradePending)
		{
			APlayerController* PC = ProbeController.Get();
			ALivingFrontierCharacter* ClientPawn = PC ? Cast<ALivingFrontierCharacter>(PC->GetPawn()) : nullptr;
			const FString ClientName = ReporterCharacterName(ClientPawn);
			if (!ClientPawn || Session->PartnerName != ClientName)
			{
				++TradeCancelWireProbeFailed;
				UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CANCEL WIRE PROBE FAILED - the offer went to '%s', not the armed client '%s'."),
					*Session->PartnerName, *ClientName);
				TradeWireStep = 0;
				if (ULFPersistenceComponent* OffererComp = TradeWireOffererComponent.Get())
				{
					Session->HandleCancelRequest(OffererComp);
				}
				return;
			}
			TradeCancelWirePhase = 1;
			TradeCancelWirePolls = 0;
			TradeWireStep = 3; // the client fires ServerCancelTrade
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade cancel wire probe - offer is pending to '%s'; the client now fires ServerCancelTrade."),
				*ClientName);
		}
		else if (TradeCancelWirePolls > 20)
		{
			++TradeCancelWireProbeFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CANCEL WIRE PROBE FAILED - offer never became pending: %s"), *Session->TradeMessage);
			return;
		}
	}
	else if (TradeCancelWirePhase == 1)
	{
		if (Session->TradeStatus == TEXT("cancelled"))
		{
			++TradeCancelWireProbePassed;
			TradeCancelWirePhase = 0;
			TradeWireStep = 0;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade cancel wire probe PASS - a client-originated ServerCancelTrade closed the offer."));
			// Chain the chat probes: the wire step needs a settled trade session and a remote pawn
			// already standing next to another player, so this is the natural place to run them.
			GetWorldTimerManager().SetTimer(ChatCheckTimer, this, &ALFAutoTestReporter::ArmChatWireProbe, 2.f, false);
			return;
		}
		if (TradeCancelWirePolls > 30)
		{
			++TradeCancelWireProbeFailed;
			TradeWireStep = 0;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CANCEL WIRE PROBE FAILED - status '%s': %s"),
				*Session->TradeStatus, *Session->TradeMessage);
			return;
		}
	}

	GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::PollTradeCancelWireProbe, 0.5f, false);
}

void ALFAutoTestReporter::PollTradeWireProbe()
{
	if (!HasAuthority() || !GetWorld() || !bTradeWireProbeActive)
	{
		return;
	}

	ALFTradeSession* Session = ALFTradeSession::Get(GetWorld());
	if (!Session)
	{
		++TradeWireProbeFailed;
		bTradeWireProbeActive = false;
		return;
	}

	++TradeWireProbePolls;
	if (Session->bTradePending)
	{
		++TradeWireProbePassed;
		bTradeWireProbeActive = false;
		UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade wire probe PASS - a client-originated ServerRequestTrade produced a pending offer."));
		// Clean up: cancel the probe offer as its offerer so the escrow goes back to the client.
		// Both clients fire the replicated ServerRequestTrade, so the offer that became pending may
		// belong to the OTHER client than the one this probe armed - cancelling as the probe's own
		// client was then refused ("Only a party to this trade can cancel it"), the trade stayed
		// pending, and the chained accept wire probe armed into "A trade is already in progress"
		// and reported a false failure (KI-035). Cancel as the ACTUAL offerer of the pending offer.
		if (ULFPersistenceComponent* PendingOfferer = Session->GetPendingOfferer())
		{
			Session->HandleCancelRequest(PendingOfferer);
		}
		else if (ULFPersistenceComponent* ClientComp = TradeWireClientComponent.Get())
		{
			Session->HandleCancelRequest(ClientComp);
		}
		TradeWireStep = 0;
		// Chain the accept wire step once the cancel has settled.
		GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::ArmTradeAcceptWireProbe, 2.f, false);
		return;
	}
	if (TradeWireProbePolls > 24)
	{
		++TradeWireProbeFailed;
		bTradeWireProbeActive = false;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE WIRE PROBE FAILED - no pending offer arrived from the client's ServerRequestTrade (message: %s)."),
			*Session->TradeMessage);
		return;
	}

	GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::PollTradeWireProbe, 0.5f, false);
}

void ALFAutoTestReporter::PollTradeSelfCheck()
{
	if (!HasAuthority() || !GetWorld() || TradeCheckPhase == 0)
	{
		return;
	}

	ALFTradeSession* Session = ALFTradeSession::Get(GetWorld());
	ALivingFrontierCharacter* Offerer = TradeOffererComponent.IsValid()
		? Cast<ALivingFrontierCharacter>(TradeOffererComponent->GetOwner()) : nullptr;
	ALivingFrontierCharacter* Partner = TradePartnerComponent.IsValid()
		? Cast<ALivingFrontierCharacter>(TradePartnerComponent->GetOwner()) : nullptr;
	auto ResumeTradeMissionTicks = [Offerer, Partner]()
	{
		if (Offerer)
		{
			if (ULFMissionComponent* M = Offerer->GetMissions())
			{
				M->SetComponentTickEnabled(true);
			}
		}
		if (Partner)
		{
			if (ULFMissionComponent* M = Partner->GetMissions())
			{
				M->SetComponentTickEnabled(true);
			}
		}
	};
	if (!Session || !Offerer || !Partner)
	{
		++TradeChecksFailed;
		UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CHECK FAILED - broker or a trading character disappeared mid-check."));
		ResumeTradeMissionTicks();
		TradeCheckPhase = 0;
		return;
	}

	++TradeCheckPolls;

	if (TradeCheckPhase == 1)
	{
		if (Session->bTradePending)
		{
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade check - offer is pending; partner accepting."));
			TradeCheckPhase = 2;
			TradeCheckPolls = 0;
			Session->HandleAcceptRequest(TradePartnerComponent.Get());
		}
		else if (TradeCheckPolls > 20)
		{
			++TradeChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CHECK FAILED - offer never became pending: %s"), *Session->TradeMessage);
			ResumeTradeMissionTicks();
			TradeCheckPhase = 0;
			return;
		}
	}
	else if (TradeCheckPhase == 2)
	{
		if (Session->TradeStatus == TEXT("accepted")
			&& Offerer->GetCredits() == TradeCreditsOffererBefore - 1
			&& Partner->GetCredits() == TradeCreditsPartnerBefore + 1)
		{
			++TradeChecksPassed;
			UE_LOG(LogLFGameplay, Log, TEXT("LFAutoTest SERVER: trade check PASS - offer accepted and reloaded; offerer credits %d -> %d, partner %d -> %d."),
				TradeCreditsOffererBefore, Offerer->GetCredits(), TradeCreditsPartnerBefore, Partner->GetCredits());
			ResumeTradeMissionTicks();
			TradeCheckPhase = 0;
			// Chain the wire probe after the accepted trade has settled and reloaded.
			GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::ArmTradeWireProbe, 2.f, false);
			return;
		}
		if (TradeCheckPolls > 30)
		{
			++TradeChecksFailed;
			UE_LOG(LogLFGameplay, Error, TEXT("LFAutoTest SERVER: TRADE CHECK FAILED - status '%s', offerer credits %d (was %d), partner credits %d (was %d): %s"),
				*Session->TradeStatus, Offerer->GetCredits(), TradeCreditsOffererBefore,
				Partner->GetCredits(), TradeCreditsPartnerBefore, *Session->TradeMessage);
			ResumeTradeMissionTicks();
			TradeCheckPhase = 0;
			return;
		}
	}

	GetWorldTimerManager().SetTimer(TradeCheckTimer, this, &ALFAutoTestReporter::PollTradeSelfCheck, 0.5f, false);
}
