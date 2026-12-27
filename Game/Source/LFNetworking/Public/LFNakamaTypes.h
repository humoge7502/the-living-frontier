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
