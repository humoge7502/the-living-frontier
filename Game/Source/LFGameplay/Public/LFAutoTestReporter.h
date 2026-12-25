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

	/** 1 once a client-originated ServerInteract has been applied by the server. */
	UPROPERTY(Replicated)
	int32 RpcProbePassed = 0;

	/** 1 if the probe was armed and no harvest arrived before the timeout. */
	UPROPERTY(Replicated)
	int32 RpcProbeFailed = 0;

	/** Server-only: increments ServerHarvests when an authoritative harvest succeeds. */
	void RecordServerHarvest();

private:
	/**
	 * Server-only. Drives one real harvest attempt through the production interaction gate on a
	 * live pawn and a live resource node, so the proof is of the shipped code path rather than of
	 * a parallel test-only path. Rejects the out-of-range attempt and accepts the in-range one.
	 */
	void RunAuthoritySelfCheck();

	/** Server-only. Waits for a remote client pawn, aims it at a node, then arms the RPC probe. */
	void ArmRpcProbe();

	/** Server-only. Fails the probe if no authoritative harvest arrived before the deadline. */
	void FailRpcProbeIfNoHarvest();

	float TickAccumulator = 0.f;
	int32 SelfCheckAttempts = 0;
	int32 RpcProbeAttempts = 0;
	int32 RpcProbeBaseline = 0;
	bool bClientWriteChecked = false;
	bool bRpcProbeFired = false;
	FTimerHandle SelfCheckTimer;
	FTimerHandle RpcProbeTimer;
};
