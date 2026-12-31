#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "LFAutoTestReporter.generated.h"

/**
 * Development-only multiplayer verification harness (NETWORKING.md §13 evidence).
 *
 * Spawned by ALivingFrontierGameMode when the process runs with `-lfautotest`. The server ticks
 * `ServerTicks` once per second and increments `ServerHarvests` on every authoritative harvest;
 * both replicate to every client. A client that displays a non-zero, advancing value from this
 * actor is showing a value it did not author, which is the honest proof of server authority.
 *
 * Inert without the switch: no actor, no ticking, no replication overhead.
 */
UCLASS()
class LFGAMEPLAY_API ALFAutoTestReporter : public AInfo
{
	GENERATED_BODY()

public:
	ALFAutoTestReporter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Replicated server heartbeat: clients can only read the value, never advance it. */
	UPROPERTY(Replicated)
	int32 ServerTicks = 0;

	/** Count of authoritative harvests the server has applied this run. */
	UPROPERTY(Replicated)
	int32 ServerHarvests = 0;

	/** Count of authority checks the server self-test ran and passed. */
	UPROPERTY(Replicated)
	int32 AuthorityChecksPassed = 0;

	/** Count of authority checks the server self-test ran and failed. */
	UPROPERTY(Replicated)
	int32 AuthorityChecksFailed = 0;

	/**
	 * Client -> server RPC probe (KI-008). The server positions a *remote* client's pawn near a node
	 * and arms this flag; the client then calls the real ALivingFrontierCharacter::Interact(), which
	 * sends the ServerInteract RPC over the wire. The server decides pass/fail from its own harvest
	 * counter, so a client cannot produce a pass by merely claiming success.
	 */
	UPROPERTY(Replicated)
	bool bRpcProbeActive = false;

	/**
	 * World location of the node the harvest probe is aimed at. Replicated (before the active flag)
	 * so the aiming client can turn its own controller toward it every tick: the server's
	 * SetControlRotation on a remote client's controller is overwritten by the client's next
	 * ServerMove, which used to make the server-side trace occasionally miss (first shot 'none').
	 */
	UPROPERTY(Replicated)
	FVector RpcProbeAimPoint = FVector::ZeroVector;

	/** 1 once a client-originated ServerInteract has been applied by the server. */
	UPROPERTY(Replicated)
	int32 RpcProbePassed = 0;

	/** 1 if the probe was armed and no harvest arrived before the timeout. */
	UPROPERTY(Replicated)
	int32 RpcProbeFailed = 0;

	/**
	 * Demolition wire probe. Armed by the server right after the harvest probe passes, for the
	 * same remote client: a completed structure owned by that client is spawned, the client
	 * fires the real DemolishStructure() (which sends ServerDemolish over the wire), and the
	 * server decides pass/fail from whether its own probe structure was actually destroyed.
	 */
	UPROPERTY(Replicated)
	bool bDemolishProbeActive = false;

	/**
	 * World location the demolish probe aims at (the body of the probe structure, not its ground
	 * origin). Replicated for the same reason as RpcProbeAimPoint: the server's attempt to turn a
	 * remote client's pawn is overwritten by that client's next ServerMove, so the client itself
	 * must aim its controller at the probe every tick while the flag is active. Without this the
	 * server-side re-trace resolved the resource node or nothing and the demolish probe timed out
	 * (KI-027 family).
	 */
	UPROPERTY(Replicated)
	FVector DemolishProbeAimPoint = FVector::ZeroVector;

	/** 1 once a client-originated ServerDemolish destroyed the probe structure. */
	UPROPERTY(Replicated)
	int32 DemolishProbePassed = 0;

	/** 1 if the demolition probe was armed and the structure still stood at the deadline. */
	UPROPERTY(Replicated)
	int32 DemolishProbeFailed = 0;

	/** Server-only: increments ServerHarvests when an authoritative harvest succeeds. */
	void RecordServerHarvest();

	/** Count of discovery-journal checks the server ran and passed. */
	UPROPERTY(Replicated)
	int32 DiscoveryChecksPassed = 0;

	/** Count of discovery-journal checks the server ran and failed. */
	UPROPERTY(Replicated)
	int32 DiscoveryChecksFailed = 0;

	/** Count of build/persistence checks the server ran and passed. */
	UPROPERTY(Replicated)
	int32 BuildChecksPassed = 0;

	/** Count of build/persistence checks the server ran and failed. */
	UPROPERTY(Replicated)
	int32 BuildChecksFailed = 0;

	/** Count of demolition-permission checks the server ran and passed. */
	UPROPERTY(Replicated)
	int32 DemolishChecksPassed = 0;

	/** Count of demolition-permission checks the server ran and failed. */
	UPROPERTY(Replicated)
	int32 DemolishChecksFailed = 0;

	/** Count of end-to-end in-game trade checks the server ran and passed. */
	UPROPERTY(Replicated)
	int32 TradeChecksPassed = 0;

	/** Count of end-to-end in-game trade checks the server ran and failed. */
	UPROPERTY(Replicated)
	int32 TradeChecksFailed = 0;

	/**
	 * Trade wire probe. Armed after the end-to-end trade check: the remote client calls
	 * ServerRequestTrade on its own persistence component (the same call the trade panel's
	 * Offer button makes), and the server decides pass/fail from whether that produced a
	 * pending offer in the broker.
	 */
	UPROPERTY(Replicated)
	bool bTradeWireProbeActive = false;

	UPROPERTY(Replicated)
	int32 TradeWireProbePassed = 0;

	UPROPERTY(Replicated)
	int32 TradeWireProbeFailed = 0;

	/**
	 * Which trade verb the remote client should fire for the next wire step:
	 * 0 = idle, 1 = ServerRequestTrade, 2 = ServerAcceptTrade, 3 = ServerCancelTrade.
	 *
	 * A single replicated step counter rather than one flag per verb: the client must act on
	 * exactly one verb at a time, and a step it has already fired must not re-fire when a later
	 * step arrives.
	 */
	UPROPERTY(Replicated)
	int32 TradeWireStep = 0;

	UPROPERTY(Replicated)
	int32 TradeAcceptWireProbePassed = 0;

	UPROPERTY(Replicated)
	int32 TradeAcceptWireProbeFailed = 0;

	UPROPERTY(Replicated)
	int32 TradeCancelWireProbePassed = 0;

	UPROPERTY(Replicated)
	int32 TradeCancelWireProbeFailed = 0;

	/** Number of structures rebuilt from the world document at server start. */
	UPROPERTY(Replicated)
	int32 WorldStructuresRestored = 0;

private:
	/**
	 * Server-only. Drives one real harvest attempt through the production interaction gate on a
	 * live pawn and a live resource node, so the proof is of the shipped code path rather than of
	 * a parallel test-only path. Rejects the out-of-range attempt and accepts the in-range one.
	 */
	void RunAuthoritySelfCheck();

	/** Server-only. Deferred check 10: out-of-combat health regeneration after damage. */
	void CheckHealthRegenResult();

	/**
	 * Server-only. Exercises the survey loop through the shipped TryScanTarget -> Discover path,
	 * so the evidence is of the production code rather than a test-only shortcut. Proves an
	 * out-of-range scan is refused, an in-range scan records a discovery, and a repeat scan of
	 * the same site pays nothing (the anti-farm guard).
	 */
	void RunDiscoverySelfCheck();

	/**
	 * Server-only. Drives the shipped build verb and asserts the result reaches persistent
	 * world state.
	 *
	 * This exists because structure persistence was implemented but never exercised in game:
	 * SaveWorld/LoadWorld had no caller a test could observe, so the claim "structures persist"
	 * rested on code existing rather than on a run. The check proves three things in order -
	 * the cost gate refuses a builder who cannot pay, the same gate accepts one who can and
	 * spawns a registered structure, and that registration drives a world save.
	 */
	void RunBuildPersistSelfCheck();

	/**
	 * Server-only. Runs after the save debounce has had time to elapse and asserts that the
	 * structure built by the previous step actually produced a world write.
	 *
	 * Split from the build step because the registry deliberately debounces saves by two
	 * seconds: checking the sequence immediately would read "no save" on a perfectly healthy
	 * build and report a false failure.
	 */
	void VerifyBuildPersistSave();

	/**
	 * Server-only. Exercises the demolition gate on a real structure: an intruder's id must be
	 * refused (the building still stands) and the owner's id must be able to remove it. Runs
	 * after the build-save check so it cannot change what that check measured.
	 */
	void RunDemolishSelfCheck();

	/** Server-only. Waits for a remote client pawn, aims it at a node, then arms the RPC probe. */
	void ArmRpcProbe();

	/**
	 * Server-only. Re-aims the probe pawn at the node every second while the probe is armed.
	 * A single aim at arm time goes stale: the pawn is teleported into the air, falls to the
	 * ground, and its old rotation then points above the node, so the re-trace misses.
	 */
	void KeepProbeAimed();

	/** Server-only. Fails the probe if no authoritative harvest arrived before the deadline. */
	void FailRpcProbeIfNoHarvest();

	/** Server-only. Polls the harvest counter every server tick; settles as soon as it rises. */
	void CheckRpcProbeHarvest();

	/** Server-only. Logs the RPC-probe verdict, then chains the demolish probe on success. */
	void SettleRpcProbe(bool bHarvestArrived);

	/**
	 * Server-only. Arms the demolition wire probe for the same remote client: spawns a completed
	 * structure owned by that client's character id, aims the pawn at it, and waits for the
	 * client-originated ServerDemolish to actually remove it.
	 */
	void ArmDemolishProbe(APlayerController* RemotePC);

	/** Server-only. Keeps the probe pawn aimed at the probe structure while the probe is live. */
	void KeepDemolishProbeAimed();

	/** Server-only. Decides pass/fail from whether the server's probe structure was destroyed. */
	void FailDemolishProbeIfNoRemoval();

	/** Server-only. Polls the probe target every server tick; settles as soon as it is gone. */
	void CheckDemolishProbeRemoval();

	/** Server-only. Logs the demolish-probe verdict, cleans up a failed probe and starts trade. */
	void SettleDemolishProbe(bool bPassed);

	/**
	 * Server-only. End-to-end trade check: picks two connected players whose persistence is
	 * ready, has the richer one offer 1 credit to the other (they are moved next to each
	 * other), lets the partner accept through the broker, then asserts the backend balances
	 * moved one credit each way and were reloaded into both characters.
	 */
	void ArmTradeSelfCheck();

	/** Server-only. Polls the broker through offer-pending then accepted/reloaded. */
	void PollTradeSelfCheck();

	/** Server-only. Arms the trade wire probe for the remote client used by the earlier probes. */
	void ArmTradeWireProbe();

	/** Server-only. Waits for the client-originated ServerRequestTrade to produce a pending offer. */
	void PollTradeWireProbe();

	/** Server-only. Raises a fresh offer for the remote client to accept over the wire. */
	void ArmTradeAcceptWireProbe();

	/** Server-only. Waits for the client-originated ServerAcceptTrade to settle the offer. */
	void PollTradeAcceptWireProbe();

	/** Server-only. Raises a fresh offer for the remote client to cancel over the wire. */
	void ArmTradeCancelWireProbe();

	/** Server-only. Waits for the client-originated ServerCancelTrade to close the offer. */
	void PollTradeCancelWireProbe();

	/**
	 * Server-only. Publishes a line with a known marker and waits for the *remote client's* RPC to
	 * deliver the same text back through the chat relay.
	 *
	 * The marker text is what makes this a proof rather than a coincidence: the server already
	 * knows which string it asked the client to say, so a line appearing with that exact text under
	 * the client's own name can only have arrived over the wire.
	 */
	void ArmChatWireProbe();
	void PollChatWireProbe();

	/**
	 * Server-only. Drives the relay's three refusals directly (empty, oversized, too soon) and
	 * checks its own counters moved. These run on the server because that is where the policy is
	 * enforced; a client cannot demonstrate a refusal it is not allowed to make.
	 */
	void RunChatRefusalSelfCheck();

	/** Marker the client is asked to send, so the pass condition is an exact text match. */
	static const TCHAR* ChatProbeMarker;

	/** Marker the remote client whispers to the host in the private-message probe leg. */
	static const TCHAR* PrivateChatProbeMarker;

	/** Display name of the host player, replicated so the remote client can address the PM probe. */
	UPROPERTY(Replicated)
	FString ChatProbeTarget;

	/** 0 = idle, 1 = the remote client should say the marker. Replicated like the trade steps. */
	UPROPERTY(Replicated)
	int32 ChatWireStep = 0;

	/** The last step this client already fired, so a repeated replicate cannot re-fire it. */
	int32 ChatWireStepFired = 0;

	UPROPERTY(Replicated)
	int32 ChatWireProbePassed = 0;

	UPROPERTY(Replicated)
	int32 ChatWireProbeFailed = 0;

	/** 1 once the three refusals were each observed to increment the relay's refusal counter. */
	UPROPERTY(Replicated)
	int32 ChatRefusalsPassed = 0;

	UPROPERTY(Replicated)
	int32 ChatRefusalsFailed = 0;

	/** Poll attempts spent waiting for the client's line to reach the relay. */
	int32 ChatWirePolls = 0;

	/** Relay AcceptedCount when the chat probe armed; a line beyond it is a new line. */
	int32 ChatWireBaselineCount = 0;

	/**
	 * Server-only. Remote-client sprint probe (KI-029): asks the remote client to request a sprint
	 * and checks the server's own copy of the pawn took it (MaxWalkSpeed moved from walk to sprint).
	 * 0 = idle, 1 = sprint on, 2 = sprint off.
	 */
	void ArmSprintWireProbe();
	void PollSprintWireProbe();

	UPROPERTY(Replicated)
	int32 SprintWireStep = 0;

	int32 SprintWireStepFired = 0;

	UPROPERTY(Replicated)
	int32 SprintWireProbePassed = 0;

	UPROPERTY(Replicated)
	int32 SprintWireProbeFailed = 0;

	/** Server-side baseline: the remote pawn's MaxWalkSpeed before the client asked for sprint. */
	float SprintWalkSpeedBaseline = 0.f;

	int32 SprintWirePolls = 0;

	/**
	 * Client-side settings-panel probe (T-039): opens the panel through the real Escape handler
	 * and confirms it is open, then closes it again. Stage 0 = not started, 1 = opened, 2 = done.
	 */
	float SettingsProbeElapsed = 0.f;
	int32 SettingsProbeStage = 0;
	int32 SettingsProbePassed = 0;
	int32 SettingsProbeFailed = 0;

	/**
	 * Client-side inventory-panel probe: opens the panel through the controller and confirms the
	 * widget reports open, then closes it the same way. Stage 0 = not started, 1 = opened, 2 = done.
	 */
	float InventoryProbeElapsed = 0.f;
	int32 InventoryProbeStage = 0;

	/**
	 * Client-side map-panel probe: opens the map through the controller and confirms the widget
	 * reports open, then closes it the same way. Stage 0 = not started, 1 = opened, 2 = done.
	 */
	float MapProbeElapsed = 0.f;
	int32 MapProbeStage = 0;

	/**
	 * Client-side crafting-panel probe: dispatches a simulated C key tap, confirms the widget
	 * reports open, taps again and confirms it closed. Stage 0 = not started, 3 = done.
	 */
	float CraftProbeElapsed = 0.f;
	int32 CraftProbeStage = 0;

	/**
	 * Client-side social-panel probe: dispatches a simulated O key tap, confirms the widget
	 * reports open, taps again and confirms it closed. Stage 0 = not started, 3 = done.
	 */
	float SocialProbeElapsed = 0.f;
	int32 SocialProbeStage = 0;

	/**
	 * Client-side character-sheet probe: simulated K key tap, open then closed check. Stage 0..3.
	 */
	float CharSheetProbeElapsed = 0.f;
	int32 CharSheetProbeStage = 0;

	/** Client-side settlement-panel probe: simulated N key tap, open then closed check. Stage 0..3. */
	float SettlementProbeElapsed = 0.f;
	int32 SettlementProbeStage = 0;

	/** Client-side mission-panel probe: simulated L key tap, open then closed check. Stage 0..3. */
	float MissionProbeElapsed = 0.f;
	int32 MissionProbeStage = 0;

	/** Client-side HUD controls-overlay probe: simulated F1 key tap, open then closed check. Stage 0..3. */
	float HudHelpProbeElapsed = 0.f;
	int32 HudHelpProbeStage = 0;

	/** Client-side accessibility probe: HUD scale 1.0 -> 1.3 -> 1.0 applied to the live HUD widget. */
	float HudScaleProbeElapsed = 0.f;
	int32 HudScaleProbeStage = 0;

	/**
	 * Client-side Frontier Guilds probe (T-233): opens the real guild panel (G), drives its own
	 * Create and Leave buttons against the backend through ServerBackendRpc and checks the panel
	 * text. Stage 0..6 (6 = done or aborted).
	 */
	float GuildProbeElapsed = 0.f;
	int32 GuildProbeStage = 0;
	FString GuildProbeTag;

	/**
	 * Client-side Frontier Exchange probe (T-236): opens the real market panel (P), checks the
	 * browse read round trip and, when the character carries a Ferrite Shard, lists one, checks
	 * MY LISTINGS and cancels it. Stage 0..7 (7 = done).
	 */
	float MarketProbeElapsed = 0.f;
	int32 MarketProbeStage = 0;

	float TickAccumulator = 0.f;

	/**
	 * Frame-time samples (milliseconds) for the performance baseline.
	 *
	 * This is the engine's own frame delta for this process, so with -nullrhi it measures
	 * simulation/network cost only and must not be quoted as rendering performance.
	 */
	TArray<float> PerfFrameSamplesMs;
	float PerfElapsedSeconds = 0.f;
	float PerfLogAccumulator = 0.f;

	/** Logs count / avg / p50 / p95 / max of the samples collected so far. */
	void LogPerformanceSummary();
	/** Server-only: the node the probe pawn is being kept aimed at, and its owning controller. */
	TWeakObjectPtr<AActor> ProbeTargetNode;
	TWeakObjectPtr<class APlayerController> ProbeController;
	int32 SelfCheckAttempts = 0;
	/** World save sequence captured immediately before the self-check built its structure. */
	int32 BuildSaveSeqBaseline = 0;
	/** Structures present in the registry before the self-check added one. */
	int32 BuildStructuresBefore = 0;
	/** Re-arms used while the build self-check waits for the asynchronous world-document load (KI-036). */
	int32 BuildCheckLoadAttempts = 0;
	/**
	 * The structure built by the build self-check. Kept so the demolition check can remove a
	 * genuinely built, registered building (not only the throwaway probe) and the restart
	 * harness can assert the reduction survives a fresh process.
	 */
	TWeakObjectPtr<class ALFStructure> BuiltCheckStructure;
	int32 RpcProbeAttempts = 0;
	int32 RpcProbeBaseline = 0;
	bool bClientWriteChecked = false;
	bool bRpcProbeFired = false;
	/** Client-side: accumulates time between probe shots so the trace runs after the teleport lands. */
	float RpcProbeFireTimer = 0.f;
	int32 RpcProbeShots = 0;
	/** Demolition wire probe state (server-side target/pawn, client-side fire bookkeeping). */
	TWeakObjectPtr<AActor> DemolishProbeTarget;
	TWeakObjectPtr<class APlayerController> DemolishProbeController;
	bool bDemolishProbeFired = false;
	float DemolishProbeFireTimer = 0.f;
	int32 DemolishProbeShots = 0;
	/** Trade end-to-end self-check state (server-only). */
	TWeakObjectPtr<class ULFPersistenceComponent> TradeOffererComponent;
	TWeakObjectPtr<class ULFPersistenceComponent> TradePartnerComponent;
	int32 TradeCreditsOffererBefore = 0;
	int32 TradeCreditsPartnerBefore = 0;
	int32 TradeCheckPhase = 0;
	int32 TradeCheckPolls = 0;
	/** ArmTradeSelfCheck retries while a newly joined character's first save is still pending. */
	int32 TradeArmRetries = 0;
	/** Check 10 (deferred): health when the regeneration check was scheduled. */
	int32 HealthRegenBaselineHealth = 0;
	TWeakObjectPtr<class ALivingFrontierCharacter> HealthRegenPawn;
	/** Trade wire probe state (server + client-side fire bookkeeping). */
	TWeakObjectPtr<class ULFPersistenceComponent> TradeWireClientComponent;
	int32 TradeWireProbePolls = 0;
	bool bTradeWireProbeFired = false;
	float TradeWireProbeFireTimer = 0.f;
	int32 TradeWireProbeShots = 0;
	/** Accept/cancel wire steps: the offerer raised server-side, and the polls waited. */
	TWeakObjectPtr<class ULFPersistenceComponent> TradeWireOffererComponent;
	int32 TradeAcceptWirePolls = 0;
	int32 TradeCancelWirePolls = 0;
	/** The last step the client has already fired, so a repeated replicate cannot re-fire it. */
	int32 TradeWireStepFired = 0;
	/** Client-side bookkeeping for the step-driven fire (accept / cancel steps). */
	int32 TradeWireStepSeen = 0;
	float TradeWireStepTimer = 0.f;
	int32 TradeWireStepShots = 0;
	/** Server-side: 0 = waiting for the offer to go pending, 1 = waiting for the verdict. */
	int32 TradeAcceptWirePhase = 0;
	int32 TradeCancelWirePhase = 0;
	FTimerHandle SelfCheckTimer;
	FTimerHandle DiscoveryCheckTimer;

	/** KI-037/KI-039: attempts left to retry the discovery self-check while waiting for a client with an uncharted journal (40 x 2 s = 80 s). */
	int32 DiscoverySkipRetries = 0;

	/** Check D: attempts spent waiting for a second fresh client before running checks A-C anyway (40 x 2 s = 80 s). */
	int32 DiscoverySecondWaitRetries = 0;
	/** KI-048: set once the discovery self-check has finished (or skipped) so the trade check can wait for its credit payouts. */
	bool bDiscoverySelfCheckSettled = false;
	/** KI-048: capped 1 s deferrals of the trade check while the discovery self-check is still pending. */
	int32 TradeDiscoveryWaitRetries = 0;
	FTimerHandle BuildCheckTimer;
	FTimerHandle RpcProbeTimer;
	FTimerHandle DemolishProbeTimer;
	FTimerHandle TradeCheckTimer;
	FTimerHandle ChatCheckTimer;
	FTimerHandle SprintCheckTimer;
	FTimerHandle HealthRegenTimer;
};
