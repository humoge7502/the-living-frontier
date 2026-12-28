#pragma once

#include "CoreMinimal.h"
#include "LFNakamaTypes.generated.h"

/**
 * One inventory stack on the wire.
 *
 * Deliberately separate from ALivingFrontierCharacter's runtime FLFInventoryEntry so the
 * network DTO can evolve independently of gameplay types, and so LFNetworking does not have
 * to depend on LFGameplay (which would create a module cycle).
 */
USTRUCT()
struct LFNETWORKING_API FLFNakamaItemStack
{
	GENERATED_BODY()

	UPROPERTY()
	FString Id;

	UPROPERTY()
	int32 Count = 0;
};

/**
 * The authoritative character document exchanged with Backend/nakama/index.js.
 *
 * Field names here are the wire contract; the backend validates every one of them and
 * rejects the whole document if any is out of range (see lf_save_character).
 */
USTRUCT()
struct LFNETWORKING_API FLFNakamaCharacterDoc
{
	GENERATED_BODY()

	/** Stable per-character id, [A-Za-z0-9_-]{1,40}. */
	UPROPERTY()
	FString CharacterId;

	/**
	 * Client-generated key for this logical save. Replaying the same key is rejected by the
	 * server as a duplicate instead of applying the mutation twice (duplication guard).
	 */
	UPROPERTY()
	FString IdempotencyKey;

	/** Monotonic per-character sequence. Must increase or the server rejects the save. */
	UPROPERTY()
	int32 Seq = 0;

	/**
	 * Revision of the economy-owned fields (credits, inventory) as stored on the backend.
	 * Trade and transfer RPCs bump it server-side without advancing Seq; a save that carries an
	 * older revision is refused with economy_conflict so it cannot overwrite an escrow or a
	 * payout. Absent on old documents -> 0.
	 */
	UPROPERTY()
	int32 EconomyRevision = 0;

	UPROPERTY()
	FString CharacterName;

	UPROPERTY()
	int32 Level = 1;

	UPROPERTY()
	int32 Xp = 0;

	/**
	 * Credit balance. Server-authoritative: the backend bounds it and only the transfer RPC may
	 * change it, so the client reports what it was told rather than what it decided.
	 */
	UPROPERTY()
	int32 Credits = 0;

	UPROPERTY()
	bool bHasScanner = false;

	UPROPERTY()
	FVector Position = FVector::ZeroVector;

	UPROPERTY()
	TArray<FLFNakamaItemStack> Inventory;

	/**
	 * Discovery journal: the site ids this character has surveyed.
	 *
	 * Order is preserved and duplicates are rejected by the backend, so this is written exactly
	 * as the player earned it. Bounded to 128 entries server-side.
	 */
	UPROPERTY()
	TArray<FString> Discoveries;

	/**
	 * Completed mission ids (server-decided, bounded to 64 by the backend). Optional on old
	 * documents; absent means none completed. Kept on the wire as "missions".
	 */
	UPROPERTY()
	TArray<FString> Missions;
};

/**
 * One player-built structure on the wire, matching the backend's structure entry shape.
 *
 * Field names are the contract with Backend/nakama/index.js validateWorld(): renaming one
 * silently drops the value rather than failing loudly, so they are kept verbatim.
 *
 * This is world state, not character state: it belongs to the shared frontier rather than to
 * the player who paid for it. OwnerId is the settlement permission key (the same id
 * LFSettlementRegistry compares), and the backend refuses an empty one because an ownerless
 * building could never be extended. FounderName is presentation only.
 */
USTRUCT()
struct LFNETWORKING_API FLFNakamaStructure
{
	GENERATED_BODY()

	/** Stable per-structure id, [A-Za-z0-9_-]{1,40}. Generated on the server at build time. */
	UPROPERTY()
	FString Id;

	/** Settlement permission key (ULFPersistenceComponent::MakeCharacterId of the builder). */
	UPROPERTY()
	FString OwnerId;

	/** Builder's display name. Presentation only - never used for a permission decision. */
	UPROPERTY()
	FString FounderName;

	UPROPERTY()
	FVector Position = FVector::ZeroVector;

	UPROPERTY()
	float Yaw = 0.f;
};

/**
 * The shared persistent world document (Backend/nakama lf_save_world / lf_load_world).
 *
 * Mirrors FLFNakamaCharacterDoc deliberately: same idempotency key + monotonic sequence contract,
 * so the same replay and rollback guards apply to world state.
 */
USTRUCT()
struct LFNETWORKING_API FLFNakamaWorldDoc
{
	GENERATED_BODY()

	UPROPERTY()
	FString IdempotencyKey;

	UPROPERTY()
	int32 Seq = 0;

	UPROPERTY()
	TArray<FLFNakamaStructure> Structures;
};

/** Outcome of a persistence RPC, including the server-side rejection reason when refused. */
USTRUCT()
struct LFNETWORKING_API FLFNakamaRpcResult
{
	GENERATED_BODY()

	UPROPERTY()
	bool bTransportOk = false;

	/** Server verdict (`ok` field). False for a rejected or invalid payload. */
	UPROPERTY()
	bool bServerOk = false;

	/** Machine-readable error id, e.g. stale_sequence / invalid_item_count. */
	UPROPERTY()
	FString Error;

	UPROPERTY()
	FString Message;

	/** True when the save was applied; false for an idempotent replay. */
	UPROPERTY()
	bool bApplied = false;

	/** True when the server recognised the idempotency key and skipped the mutation. */
	UPROPERTY()
	bool bDuplicate = false;

	UPROPERTY()
	int32 StoredSeq = 0;

	UPROPERTY()
	bool bFound = false;
};
