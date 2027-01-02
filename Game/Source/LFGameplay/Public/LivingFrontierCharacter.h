#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "LFStructure.h"
#include "LFNakamaTypes.h"
#include "LivingFrontierCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class ULFPersistenceComponent;
class ULFMissionComponent;

/** One inventory row. UnrealHeaderTool cannot replicate TMap, so stacks live in a TArray. */
USTRUCT()
struct FLFInventoryEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FName ResourceId;

	UPROPERTY()
	int32 Count = 0;
};

/**
 * Player character: third-person movement/camera, sprint, jump, and the interaction verbs.
 * Phase 2: inventory/scanner state is server-authoritative and replicated; interaction is a
 * server RPC that re-traces on the server (Documentation/NETWORKING.md §4/§7).
 * Placeholder cube mesh: replaced by the character-artist pipeline in Phase 1 art tasks.
 */
UCLASS()
class LFGAMEPLAY_API ALivingFrontierCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ALivingFrontierCharacter();

	virtual void BeginPlay() override;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	virtual void Tick(float DeltaSeconds) override;

	/** Inventory mutations. Server-authoritative: these no-op on clients. */
	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	void AddResource(FName ResourceId, int32 Count);

	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	int32 GetResourceCount(FName ResourceId) const;

	/** Read-only view of the replicated stacks for UI (inventory panel). */
	const TArray<FLFInventoryEntry>& GetInventory() const { return Inventory; }

	/** Spends resources if affordable. Returns false (no mutation) when short. */
	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	bool RemoveResource(FName ResourceId, int32 Count);

	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	bool HasScanner() const { return bHasScanner; }

	/** Server-authoritative credit balance. Clients read the replicated value only. */
	UFUNCTION(BlueprintCallable, Category = "LF|Economy")
	int32 GetCredits() const { return Credits; }

	/** Server-only. Credits a character from an authoritative source (harvest bounty, transfer). */
	UFUNCTION(BlueprintCallable, Category = "LF|Economy")
	void AddCredits(int32 Amount);

	/** Server-only. Spends credits if affordable; returns false with no mutation when short. */
	UFUNCTION(BlueprintCallable, Category = "LF|Economy")
	bool SpendCredits(int32 Amount);

	/**
	 * Replicated progression. Clients read these; only the server advances them.
	 * Named GetProgressionLevel, not GetLevel: AActor already declares GetLevel(), and a
	 * UFUNCTION of the same name is rejected by UnrealHeaderTool as an incompatible override.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Progression")
	int32 GetProgressionLevel() const { return Level; }

	UFUNCTION(BlueprintCallable, Category = "LF|Progression")
	int32 GetXp() const { return Xp; }

	/** XP still required to reach the next level, given the current XP total. */
	UFUNCTION(BlueprintCallable, Category = "LF|Progression")
	int32 GetXpToNextLevel() const;

	/** True once the Survey Scanner has been crafted; gates the scan verb. */
	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	bool CanScan() const { return bHasScanner; }

	/**
	 * Server-only. Adds XP and applies any level-ups it earns.
	 * Returns the number of levels gained so callers can announce them.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Progression")
	int32 AwardXp(int32 Amount);

	/** Crafting reward: extends interact range (Survey Scanner). Server-only mutation. */
	UFUNCTION(BlueprintCallable, Category = "LF|Inventory")
	void GrantScanner();

	/** Shared camera trace used by Interact() and the HUD prompt. Null when nothing in range. */
	UFUNCTION(BlueprintCallable, Category = "LF|Interact")
	AActor* TraceInteractTarget() const;

	/** Server-side harvest/craft entry point (re-validates range against the given target). */
	UFUNCTION(BlueprintCallable, Category = "LF|Interact")
	bool TryInteractWith(AActor* Target);

	/**
	 * The interact verb, bound to the Interact input action. Public so the multiplayer harness can
	 * drive the *same* path a player does — including the client -> ServerInteract RPC — instead of
	 * calling server-side functions directly, which would leave the RPC wire path unproven (KI-008).
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Interact")
	void Interact();

	/**
	 * How far in front of the player a structure may be placed. Deliberately shorter than the
	 * interact range: you build at your feet, not across the basin, and a short reach keeps the
	 * placement point somewhere the server can re-derive from the pawn's own transform.
	 */
	static constexpr float BuildRangeCm = 400.f;

	/**
	 * The build verb: spends resources and places a structure where the player is looking.
	 * Same shape as Interact() — the client asks, the server decides — so a modified client
	 * cannot place free buildings or pick an arbitrary location.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	void BuildStructure();

	/**
	 * The beacon verb (Shift+B). Same client-asks/server-decides shape as BuildStructure(); the
	 * only difference the server accepts is which type it places, and it re-derives the site.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	void BuildBeacon();

	/**
	 * The demolish verb, bound to the Demolish input action. Client asks, server decides: the
	 * server re-traces the target and re-validates range and ownership itself, so a modified
	 * client can neither name an arbitrary building nor claim to be its owner.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	void DemolishStructure();

	/**
	 * Server-side demolish entry point. Re-checks range against Target and derives the caller's
	 * owner id from the same identity the build transaction recorded. Exposed so the automation
	 * self-check drives the production gate rather than destroying actors directly.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	bool TryDemolishTarget(AActor* Target);

	/**
	 * Opens or closes the survey archive. Client-side presentation only: it reads the replicated
	 * journal and never mutates it, so a client cannot use this to invent a discovery.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	void ToggleJournal();

	/** Server-side placement point, derived from the pawn rather than trusted from the client. */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	FVector FindBuildSite() const;

	/**
	 * Server-only construction entry point. Returns the structure it built, or null when the
	 * player could not pay. Exposed so the automation self-check exercises the same production
	 * gate a player goes through instead of spawning actors behind its back.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	AActor* TryBuildAt(const FVector& Site);

	/**
	 * Server-only construction of a specific structure type. Not a UFUNCTION: the type is chosen
	 * by a shipped input action, never by a value the client can put on the wire.
	 */
	AActor* TryBuildAtType(const FVector& Site, ELFStructureType Type);

	/** Structures this player has completed. Server-side count, used by the self-check. */
	UFUNCTION(BlueprintCallable, Category = "LF|Build")
	int32 GetStructuresBuilt() const { return StructuresBuilt; }

	/**
	 * Persistence support. Export returns every inventory stack in the wire DTO shape; Restore
	 * replaces authoritative state with what came back from the backend and replicates it.
	 * Both are server-only (clients receive the result through normal replication).
	 */
	TArray<FLFNakamaItemStack> ExportInventoryForPersistence() const;
	void RestorePersistedState(bool bInHasScanner, const TArray<FLFNakamaItemStack>& Stacks, const FVector& Position);

	/**
	 * True when Position is inside the playable world volume (same bounds as the KI-024
	 * out-of-world recovery). Shared with persistence so a stored position outside that volume
	 * is never restored and never written.
	 */
	static bool IsPositionInPlayableWorld(const FVector& Position);

	/** Server-only. Applies a loaded credit balance, clamped to the backend's ceiling. */
	void RestoreCredits(int32 InCredits);

	/** Server-only. Applies loaded progression, clamped to the backend's bounds. */
	void RestoreProgression(int32 InLevel, int32 InXp);

	/** Wired by the game mode; friendships live in the game mode, not the pawn. */
	ULFPersistenceComponent* GetPersistence() const { return PersistenceComponent; }

	/** Server-side mission chain tracker (completion + one-time rewards) for this character. */
	ULFMissionComponent* GetMissions() const { return MissionComponent; }

	/**
	 * Sends a chat line: directly on the server, over the wire from a client.
	 *
	 * Public because it is a player-facing verb, like Interact() and BuildStructure(): the HUD's
	 * chat panel calls it on the local pawn. It carries no authority of its own - on a client it
	 * only forwards to ServerSay, and the server-side relay decides what is actually published.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Social")
	void Say(const FString& Text);

	/**
	 * Sends a private chat line to one online player by display name: directly on the server,
	 * over the wire from a client. The server resolves the recipient and validates the text;
	 * a client cannot name a controller or address the replicated public relay with this call.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Social")
	void Whisper(const FString& TargetName, const FString& Text);

	/**
	 * Player-facing sprint verb (KI-029 probe): the same BeginSprint/EndSprint the input bindings
	 * call, made callable by a probe on the local pawn. On a client it forwards to the server.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Movement")
	void RequestSprint(bool bWantsSprint);

	/**
	 * Player-facing craft verb (crafting panel): the server finds a workbench within reach and
	 * runs the real craft - the same production transaction interacting with the bench uses.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Crafting")
	void RequestCraftScanner();

	/** Player-facing craft verb: crafts a Field Medkit at the nearest workbench in reach. */
	UFUNCTION(BlueprintCallable, Category = "LF|Crafting")
	void RequestCraftMedkit();

	/** Player-facing use verb (Medkit): consumes one Field Medkit to heal. On a client it forwards to the server. */
	UFUNCTION(BlueprintCallable, Category = "LF|Survival")
	void RequestUseMedkit();

	/**
	 * Server-only. Consumes one Field Medkit ("Medkit" inventory stack) and heals MedkitHealAmount,
	 * capped at the maximum health. Returns false (and consumes nothing) when already at full health
	 * or carrying no Medkit.
	 */
	bool TryUseMedkit();

protected:
	void MoveForward(float Value);
	void MoveRight(float Value);
	void TurnAtRate(float Value);
	void LookUpAtRate(float Value);
	void BeginSprint();
	void EndSprint();
	/** Hold-to-crouch (LeftControl). Standard ACharacter crouch - the CharacterMovementComponent
	 *  carries the held crouch state to the server like jump; no custom RPC. */
	void OnCrouchPressed();
	void OnCrouchReleased();

	/**
	 * Client -> server interaction request. The server re-runs the trace itself, so a client
	 * cannot name an arbitrary actor as the target (NETWORKING.md: never trust the client).
	 */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerInteract();

	/** Client -> server scan request. Same rule: the server re-traces, the client names nothing. */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerScan();

	/** Client -> server build request. Carries no target: the server derives the site itself. */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerBuild();

	/** Client -> server beacon build request. Carries no target: the server derives the site. */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerBuildBeacon();

	/** Client -> server demolish request. Carries no target: the server re-traces the aiming pawn. */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerDemolish();

	/**
	 * Client -> server chat request. The text is the only thing the client chooses, and the server
	 * re-validates it (length, emptiness, rate) before publishing it under the sender's own name.
	 */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSay(const FString& Text);

	/**
	 * Client -> server private-message request. The server resolves the recipient by name and
	 * delivers only to that player's controller; validation bounds both strings before the wire.
	 */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerWhisper(const FString& TargetName, const FString& Text);

	/**
	 * Client -> server sprint intent (KI-029). BeginSprint/EndSprint used to run only on the local
	 * copy of the pawn, so a remote client's sprint never reached the server's authoritative state.
	 * The server re-checks the stamina reserve before honouring a start.
	 */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSetSprinting(bool bWantsSprint);

	/** Client -> server craft request. Carries no target: the server finds a nearby workbench. */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerCraftScanner();

	/** Server-only. Nearest workbench within reach, then ALFWorkbench::TryCraftScanner. */
	void TryCraftScannerNearby();

	/** Client -> server Field Medkit craft request. Carries no target: the server finds a nearby workbench. */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerCraftMedkit();

	/** Client -> server Field Medkit use request. No payload: the server decides from its own state. */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerUseMedkit();

	/** Server-only. Nearest workbench within reach, then ALFWorkbench::TryCraftMedkit. */
	void TryCraftMedkitNearby();

	UFUNCTION()
	void OnRep_Inventory();

	UFUNCTION()
	void OnRep_HasScanner();

	UFUNCTION()
	void OnRep_Credits();

	UFUNCTION()
	void OnRep_Progression();

	UFUNCTION()
	void OnRep_Discoveries();

	UFUNCTION()
	void OnRep_Missions();

	public:
	UFUNCTION()
	void OnRep_Health();

	/** Server-authoritative health. Clients read the replicated value only. */
	int32 GetHealth() const { return Health; }
	/** Current maximum health: base 100 plus +10 for each level above 1 (the level-up reward). */
	int32 GetMaxHealth() const { return BaseMaxHealth + (Level - 1) * HealthPerLevel; }

	/**
	 * Death/respawn feedback (T-179): server-owned counter, incremented once per death in
	 * DieAndRespawn. Clients read the replicated value so the HUD can show a respawn notice.
	 * WasLastRespawnAtBeacon is true when that respawn stood the character beside its Aether Beacon
	 * (false = basin spawn).
	 */
	int32 GetRespawnCount() const { return RespawnCount; }
	bool WasLastRespawnAtBeacon() const { return LastRespawnKind == 1; }

	/** Sprint reserve, 0..MaxStamina. Server-owned and replicated; the HUD reads it verbatim. */
	UFUNCTION(BlueprintCallable, Category = "LF|Survival")
	float GetStamina() const { return Stamina; }
	UFUNCTION(BlueprintCallable, Category = "LF|Survival")
	float GetMaxStamina() const { return MaxStamina; }

	/**
	 * Discovery journal (the exploration pillar's record of progress).
	 *
	 * Server-owned and replicated: the client displays it but cannot write it. RecordDiscovery
	 * is called by ALFDiscoverySite::Discover on the server only, and returns false when the
	 * site is already known - which is what stops a repeat scan from paying XP twice.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	bool RecordDiscovery(FName SiteId);

	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	bool HasDiscovered(FName SiteId) const;

	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	int32 GetDiscoveryCount() const { return Discoveries.Num(); }

	/** Journal contents for the HUD archive line, newest last. */
	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	const TArray<FString>& GetDiscoveries() const { return Discoveries; }

	/** Server-only. Replaces the journal with what the backend returned for this character. */
	void RestoreDiscoveries(const TArray<FString>& InDiscoveries);

	/** Completed mission ids (server-owned, replicated for UI). */
	UFUNCTION(BlueprintCallable, Category = "LF|Missions")
	const TArray<FString>& GetCompletedMissions() const { return CompletedMissions; }

	UFUNCTION(BlueprintCallable, Category = "LF|Missions")
	bool HasCompletedMission(const FString& MissionId) const;

	/** Server-only. Adds one mission id once; false when already present, empty or unsafe. */
	bool AddCompletedMission(const FString& MissionId);

	/** Server-only. Replaces the completed list with the stored document's list. */
	void RestoreMissions(const TArray<FString>& InMissions);

	/**
	 * The scan verb, bound to the Scan input action.
	 *
	 * Requires the Survey Scanner: before it is crafted there is nothing to survey *with*, and
	 * giving every player a free scan would remove the reason to craft anything. Like Interact(),
	 * this is public so the multiplayer harness can drive the real client -> server path.
	 */
	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	void Scan();

	/** Shared trace used by Scan() and the HUD's survey prompt. Null when nothing is in range. */
	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	AActor* TraceScannableTarget() const;

	/** Server-only. Re-validates range against the given site before recording a discovery. */
	UFUNCTION(BlueprintCallable, Category = "LF|Discovery")
	bool TryScanTarget(AActor* Target);

	/**
	 * Damage entry point. Server-only: a client calling this does nothing, so a modified client
	 * cannot damage itself or another player. The predator calls this on lunge (LFCreature).
	 */
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

private:
	void ApplyScannerState(bool bNewHasScanner);

	/** Local feedback sounds, loaded in BeginPlay from /Game/Audio (original synthesized set). */
	UPROPERTY()
	TObjectPtr<class USoundBase> ScanPingSound;

	UPROPERTY()
	TObjectPtr<class USoundBase> DeniedSound;

	/** Footstep scuff, played on a timer while this client's own pawn walks on the ground (S_Footstep). */
	UPROPERTY()
	TObjectPtr<class USoundBase> FootstepSound;

	/** Seconds until the next footstep; 0 means ready to step. Client presentation only. */
	float FootstepTimer = 0.f;

	UPROPERTY()
	TObjectPtr<class UStaticMeshComponent> ExplorerBodyMesh;

	float BodyBaseZ = -96.f;
	FVector BodyBaseScale = FVector::OneVector;
	float LocomotionPhase = 0.f;
	float LastBodyYaw = 0.f;
	float SmoothedBank = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "LF|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, Category = "LF|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	/** Server-only save/load of authoritative state (Backend/nakama). */
	UPROPERTY(VisibleAnywhere, Category = "LF|Persistence")
	TObjectPtr<ULFPersistenceComponent> PersistenceComponent;

	/** Server-only mission chain tracker. */
	UPROPERTY(VisibleAnywhere, Category = "LF|Missions")
	TObjectPtr<ULFMissionComponent> MissionComponent;

	/** Server-owned source of truth; clients receive replicas. */
	UPROPERTY(ReplicatedUsing = OnRep_Inventory)
	TArray<FLFInventoryEntry> Inventory;

	UPROPERTY(ReplicatedUsing = OnRep_HasScanner)
	bool bHasScanner = false;

	/**
	 * Replicated currency. Bounded by the same ceiling the backend enforces so a bug here cannot
	 * produce a balance the server-side validator would then reject on the next save.
	 */
	UPROPERTY(ReplicatedUsing = OnRep_Credits)
	int32 Credits = 0;

	static constexpr int32 MaxCredits = 1000000000;

	/**
	 * Progression. Previously the save file wrote level 1 / xp 0 as constants, so a character
	 * could never advance; these are the real values now, replicated and persisted.
	 * Bounds mirror the backend's validation (1..200, 0..1e8) so a local bug cannot produce a
	 * document the server would reject on the next save.
	 */
	UPROPERTY(ReplicatedUsing = OnRep_Progression)
	int32 Level = 1;

	UPROPERTY(ReplicatedUsing = OnRep_Progression)
	int32 Xp = 0;

	/** Replicated health, 0..MaxHealth. Reaching 0 respawns the pawn (DieAndRespawn). */
	UPROPERTY(ReplicatedUsing = OnRep_Health)
	int32 Health = 100;

	/** Death/respawn feedback (T-179): server-side count of deaths, replicated for the HUD toast. */
	UPROPERTY(Replicated)
	int32 RespawnCount = 0;

	/** 1 when the last respawn was at this character's Aether Beacon, 0 for the basin spawn. */
	UPROPERTY(Replicated)
	uint8 LastRespawnKind = 0;

	/** Replicated sprint reserve. Spent while actually sprinting, regenerates when not. */
	UPROPERTY(Replicated)
	float Stamina = 100.f;

	/** Server-only: seconds since this pawn last took damage; gates out-of-combat regen. */
	float TimeSinceDamage = 0.f;

	/** Server-only: fractional health accumulated toward the next whole regeneration point. */
	float HealthRegenAccumulator = 0.f;

	/**
	 * Discovery journal, server-owned. FString rather than FName because this is the exact wire
	 * shape the backend stores and validates; converting on every save would be wasted work.
	 */
	UPROPERTY(ReplicatedUsing = OnRep_Discoveries)
	TArray<FString> Discoveries;

	/** Mirrors MAX_DISCOVERIES in Backend/nakama/index.js. */
	static constexpr int32 MaxDiscoveries = 128;

	/** Completed mission ids, server-owned and replicated so clients can show mission progress. */
	UPROPERTY(ReplicatedUsing = OnRep_Missions)
	TArray<FString> CompletedMissions;

	/** Mirrors MAX_MISSIONS in Backend/nakama/index.js. */
	static constexpr int32 MaxMissions = 64;

	static constexpr int32 BaseMaxHealth = 100;
	/** Health restored by consuming one Field Medkit ("Medkit" inventory stack). */
	static constexpr int32 MedkitHealAmount = 40;
	/** Extra maximum health granted for every level above 1. */
	static constexpr int32 HealthPerLevel = 10;

	/** Sprint reserve ceiling. */
	static constexpr float MaxStamina = 100.f;

	/** Reserve spent per second of actual sprinting, and regained per second when not sprinting. */
	static constexpr float StaminaDrainPerSecond = 15.f;
	static constexpr float StaminaRegenPerSecond = 10.f;
	/** Out-of-combat health regeneration: starts after this delay and heals this much per second. */
	static constexpr float HealthRegenDelaySeconds = 8.f;
	static constexpr float HealthRegenPerSecond = 4.f;

	/** True while the sprint speed is applied (server-side state; not replicated). */
	bool bSprinting = false;

	/** Server-only. Resets health and returns the pawn to the basin spawn after a death. */
	void DieAndRespawn();

	static constexpr int32 MaxLevel = 200;
	static constexpr int32 MaxXp = 100000000;

	/** Total XP required to have reached the given level. Level 1 needs 0. */
	static int32 TotalXpForLevel(int32 InLevel);

	static constexpr float WalkSpeed = 600.f;
	static constexpr float SprintSpeed = 950.f;
	static constexpr float BaseInteractRangeCm = 350.f;
	static constexpr float ScannerInteractRangeCm = 650.f;

	/**
	 * Reach of the survey scan, in cm.
	 *
	 * Deliberately longer than any hand-interaction range: the scanner's purpose is to chart a
	 * site from a distance, so scanning an anomaly you are standing on would defeat the point.
	 * Independent of InteractRangeCm so crafting the scanner still changes hand reach without
	 * coupling the two verbs together.
	 */
	static constexpr float ScanRangeCm = 1600.f;

	/**
	 * Recovery for a pawn that leaves the world (KI-024).
	 *
	 * Observed 2026-12-26: a client pawn sat at Z=97474 and fell at ~5000 cm/s. The basin ground
	 * slab is 400 m across at Z=0, so anything far above or well below it is nowhere near playable
	 * space. Left alone the pawn falls forever and the player is stuck. The check runs on the
	 * server only and returns the pawn to a known-good spawn.
	 */
	static constexpr float KillZ = -2000.f;
	static constexpr float MaxWorldZ = 20000.f;

	/** Server-only. True when the pawn is far outside the basin's playable volume. */
	bool IsOutOfWorld() const;

	/** Server-only. Teleports the pawn back to a safe spawn and kills its velocity. */
	void RecoverFromOutOfWorld();

	/** Returns the stack for ResourceId, or nullptr when absent. */
	FLFInventoryEntry* FindInventoryEntry(FName ResourceId);
	const FLFInventoryEntry* FindInventoryEntry(FName ResourceId) const;

	float InteractRangeCm = BaseInteractRangeCm; // extended to 650 by the Survey Scanner

	/** Seconds between out-of-world checks; the pawn cannot travel far in this window. */
	float OutOfWorldCheckAccumulator = 0.f;
	static constexpr float OutOfWorldCheckInterval = 0.5f;

	/** Number of structures this player has paid for. Server-side tally for the self-check. */
	int32 StructuresBuilt = 0;
};
