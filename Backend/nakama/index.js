// THE LIVING FRONTIER - Nakama authoritative persistence module.
//
// Closes KI-009 ("no persistence"): character state is written to the Nakama storage
// engine, which is backed by PostgreSQL and is atomic per write call.
//
// Design rules enforced here (Documentation/SECURITY.md, Documentation/NETWORKING.md):
//   1. The server owns character state. The client may only *request* a save.
//   2. Every save carries a client idempotency key. Replaying a key returns the stored
//      result instead of applying the mutation twice (duplication defence).
//   3. Every save carries a monotonic sequence number. A save whose sequence is not
//      greater than the stored one is rejected, so a client cannot roll state backwards
//      (rollback -> duplication exploit).
//   4. Payloads are validated and bounded before they reach storage.
//   5. Writes are compare-and-swap on the storage version, so two concurrent saves cannot
//      silently clobber one another.
//
// The idempotency key lives *inside* the character document rather than in a second
// record, so "apply mutation" and "remember the key" are one atomic storageWrite.

var COLLECTION = 'lf_character';
var LEDGER_COLLECTION = 'lf_transfer';
var TRADE_COLLECTION = 'lf_trade';
/** Chat archive: appended by the game server relay, one bounded record under the system user. */
var CHAT_COLLECTION = 'lf_chat';
var CHAT_KEY = 'chat_main';
var MAX_CHAT_MESSAGES = 200;
var MAX_CHAT_SPEAKER = 40;
var MAX_CHAT_TEXT = 160;
/**
 * Player-built world state (structures). A shared persistent world is not owned by any one
 * player, so it is stored under Nakama's nil user id — the documented way to keep a
 * server-owned record — rather than under whoever happened to save first.
 */
var WORLD_COLLECTION = 'lf_world';
var WORLD_KEY = 'world_main';
var SYSTEM_USER_ID = '00000000-0000-0000-0000-000000000000';
/**
 * The game server authenticates as its own dev account (see ULFBackendConfig::DevEmailDomain and
 * the "world_main" identity in ALFSettlementRegistry). Only that account may read or rewrite the
 * shared world document: every other RPC identity is a player, and a player must not be able to
 * overwrite what other players have built (2026-12-28: any authenticated player could - the
 * world RPCs had no caller check, and lf_load_world answered a random player's token).
 */
var WORLD_OWNER_EMAIL = 'world_main@livingfrontier.local';
function isWorldServerAccount(ctx, nk) {
    try {
        var account = nk.accountGetId(ctx.userId);
        if (account && typeof account.email === 'string' && account.email.toLowerCase() === WORLD_OWNER_EMAIL) {
            return true;
        }
    } catch (e) {
        // fall through to refuse
    }
    return false;
}
/** Bounded so one document stays inside a single storage record. */
var MAX_STRUCTURES = 512;
/** How long an open offer holds the offerer's escrowed credits before it can be refunded. */
var TRADE_TTL_SECONDS = 300;
var MAX_INVENTORY_ENTRIES = 64;
/**
 * Cap on remembered discovery-site ids. The whole document is rewritten on every save, so this
 * is a payload-size guard as much as a gameplay one: 128 ids of <=40 chars stays well inside a
 * single storage record.
 */
var MAX_DISCOVERIES = 128;
/** Cap on persisted completed mission ids. */
var MAX_MISSIONS = 64;
/** Maximum characters one account may own. Bounded so the selection list stays small. */
var MAX_CHARACTERS = 8;
/**
 * Cap on persisted player-built structures. Each entry is ~90 bytes of JSON, so 200 keeps the
 * whole document comfortably inside a single storage record while still being far more than any
 * player will build in a session.
 */
var MAX_STRUCTURES = 200;
/**
 * Cap on persisted settlements. A settlement is normally derived from its structures, but a
 * settlement whose last structure was demolished must keep its claimed ground across a
 * restart, so it is stored as its own small record.
 */
var MAX_SETTLEMENTS = 128;
var MAX_STACK = 1000000;
var MAX_COORD = 200000.0; // world guard rail (cm)
var MAX_LEVEL = 200;
var MAX_XP = 100000000;
var MAX_CREDITS = 1000000000;
var MIN_NAME = 1;
var MAX_NAME = 32;

/** Reject anything that is not a safe short identifier. */
function isSafeId(value) {
    if (typeof value !== 'string') {
        return false;
    }
    if (value.length < 1 || value.length > 40) {
        return false;
    }
    return /^[A-Za-z0-9_-]+$/.test(value);
}

/** Lowercase hex from the runtime RNG. Used only for opaque ids, not for secrets. */
function randomHex(length) {
    var out = '';
    var alphabet = '0123456789abcdef';
    for (var i = 0; i < length; i++) {
        out += alphabet[Math.floor(Math.random() * alphabet.length)];
    }
    return out;
}

function isFiniteNumber(value) {
    return typeof value === 'number' && isFinite(value);
}

function isIntegerInRange(value, min, max) {
    return isFiniteNumber(value) && Math.floor(value) === value && value >= min && value <= max;
}

function fail(code, message) {
    return { ok: false, error: code, message: message };
}

/**
 * Validates an untrusted save payload. Returns { ok: true, value: <normalised> }
 * or { ok: false, error, message }.
 */
function validatePayload(raw) {
    if (!raw || typeof raw !== 'object') {
        return fail('invalid_payload', 'payload must be a JSON object');
    }

    if (!isSafeId(raw.characterId)) {
        return fail('invalid_character_id', 'characterId must match [A-Za-z0-9_-]{1,40}');
    }
    if (!isSafeId(raw.idempotencyKey)) {
        return fail('invalid_idempotency_key', 'idempotencyKey must match [A-Za-z0-9_-]{1,40}');
    }
    if (!isIntegerInRange(raw.seq, 1, 2147483647)) {
        return fail('invalid_seq', 'seq must be a positive integer');
    }
    // Revision of the economy-owned fields (credits, inventory). Trade and transfer RPCs bump
    // it server-side; a save built from an older balance is refused instead of overwriting the
    // escrow (see saveCharacter's economy_conflict guard). Optional for older clients -> 0.
    var economyRevision = raw.economyRevision === undefined ? 0 : raw.economyRevision;
    if (!isIntegerInRange(economyRevision, 0, 2147483647)) {
        return fail('invalid_economy_revision', 'economyRevision must be a non-negative integer');
    }
    if (typeof raw.name !== 'string' || raw.name.length < MIN_NAME || raw.name.length > MAX_NAME) {
        return fail('invalid_name', 'name must be 1-32 characters');
    }
    if (!isIntegerInRange(raw.level, 1, MAX_LEVEL)) {
        return fail('invalid_level', 'level out of range');
    }
    if (!isIntegerInRange(raw.xp, 0, MAX_XP)) {
        return fail('invalid_xp', 'xp out of range');
    }
    if (typeof raw.hasScanner !== 'boolean') {
        return fail('invalid_scanner', 'hasScanner must be a boolean');
    }

    // Currency is server-authoritative like everything else: a client may *report* a balance it
    // already had, but only the transfer RPC may change it. Bounding it here stops a hostile
    // document from smuggling in an absurd balance that the transfer logic would then honour.
    var credits = raw.credits === undefined ? 0 : raw.credits;
    if (!isIntegerInRange(credits, 0, MAX_CREDITS)) {
        return fail('invalid_credits', 'credits must be an integer in [0, ' + MAX_CREDITS + ']');
    }

    if (!raw.position || typeof raw.position !== 'object' ||
        !isFiniteNumber(raw.position.x) || !isFiniteNumber(raw.position.y) || !isFiniteNumber(raw.position.z)) {
        return fail('invalid_position', 'position must be {x,y,z} numbers');
    }
    if (Math.abs(raw.position.x) > MAX_COORD || Math.abs(raw.position.y) > MAX_COORD || Math.abs(raw.position.z) > MAX_COORD) {
        return fail('position_out_of_bounds', 'position outside the world guard rail');
    }

    if (!raw.inventory || Object.prototype.toString.call(raw.inventory) !== '[object Array]') {
        return fail('invalid_inventory', 'inventory must be an array');
    }
    if (raw.inventory.length > MAX_INVENTORY_ENTRIES) {
        return fail('inventory_too_large', 'inventory exceeds ' + MAX_INVENTORY_ENTRIES + ' entries');
    }

    var inventory = [];
    var seen = {};
    for (var i = 0; i < raw.inventory.length; i++) {
        var entry = raw.inventory[i];
        if (!entry || typeof entry !== 'object') {
            return fail('invalid_inventory_entry', 'inventory entry ' + i + ' is not an object');
        }
        if (!isSafeId(entry.id)) {
            return fail('invalid_item_id', 'inventory entry ' + i + ' has an invalid item id');
        }
        if (!isIntegerInRange(entry.count, 0, MAX_STACK)) {
            return fail('invalid_item_count', 'inventory entry ' + i + ' count out of range');
        }
        // Duplicate ids would let a client smuggle two stacks of the same item past the
        // stack limit; collapse them under server control instead of trusting the shape.
        if (seen[entry.id]) {
            return fail('duplicate_item_id', 'inventory contains duplicate item id ' + entry.id);
        }
        seen[entry.id] = true;
        inventory.push({ id: entry.id, count: entry.count });
    }

    // Discovery journal. Same treatment as inventory: a list of ids the client claims to have
    // surveyed. It is a record of *player progress*, not an authority the client can spend, so
    // validating shape and cardinality is sufficient - there is nothing here to smuggle value
    // through. Duplicates are refused for the same reason as inventory: they would make the
    // journal grow without bound and let a client inflate its own save size.
    var discoveries = raw.discoveries === undefined ? [] : raw.discoveries;
    if (Object.prototype.toString.call(discoveries) !== '[object Array]') {
        return fail('invalid_discoveries', 'discoveries must be an array');
    }
    if (discoveries.length > MAX_DISCOVERIES) {
        return fail('discoveries_too_large', 'discoveries exceeds ' + MAX_DISCOVERIES + ' entries');
    }
    var cleanDiscoveries = [];
    var seenDiscovery = {};
    for (var d = 0; d < discoveries.length; d++) {
        var siteId = discoveries[d];
        if (!isSafeId(siteId)) {
            return fail('invalid_discovery_id', 'discoveries entry ' + d + ' is not a valid site id');
        }
        if (seenDiscovery[siteId]) {
            return fail('duplicate_discovery_id', 'discoveries contains duplicate site id ' + siteId);
        }
        seenDiscovery[siteId] = true;
        cleanDiscoveries.push(siteId);
    }

    // Mission completion ids. Same treatment as the journal: shape and cardinality only. Which
    // missions exist and when they are earned is decided by the authoritative game server, not
    // here. Optional so documents written before the mission system still load (-> []).
    var missions = raw.missions === undefined ? [] : raw.missions;
    if (Object.prototype.toString.call(missions) !== '[object Array]') {
        return fail('invalid_missions', 'missions must be an array');
    }
    if (missions.length > MAX_MISSIONS) {
        return fail('missions_too_large', 'missions exceeds ' + MAX_MISSIONS + ' entries');
    }
    var cleanMissions = [];
    var seenMission = {};
    for (var m = 0; m < missions.length; m++) {
        var missionId = missions[m];
        if (!isSafeId(missionId)) {
            return fail('invalid_mission_id', 'missions entry ' + m + ' is not a valid mission id');
        }
        if (seenMission[missionId]) {
            return fail('duplicate_mission_id', 'missions contains duplicate mission id ' + missionId);
        }
        seenMission[missionId] = true;
        cleanMissions.push(missionId);
    }

    return {
        ok: true,
        value: {
            characterId: raw.characterId,
            idempotencyKey: raw.idempotencyKey,
            seq: raw.seq,
            economyRevision: economyRevision,
            name: raw.name,
            level: raw.level,
            xp: raw.xp,
            credits: credits,
            hasScanner: raw.hasScanner,
            position: { x: raw.position.x, y: raw.position.y, z: raw.position.z },
            inventory: inventory,
            discoveries: cleanDiscoveries,
            missions: cleanMissions
        }
    };
}

/** Best-effort audit trail. Never fails the save: the mutation is already committed. */
function audit(logger, nk, userId, characterId, seq, action) {
    try {
        nk.sqlExec(
            'INSERT INTO lf_audit_log (user_id, character_id, seq, action) VALUES ($1, $2, $3, $4)',
            [userId, characterId, seq, action]
        );
    } catch (e) {
        logger.warn('lf audit write failed for %s: %s', characterId, e);
    }
}

function readCharacter(nk, userId, characterId) {
    var records = nk.storageRead([{
        collection: COLLECTION,
        key: characterId,
        userId: userId
    }]);
    return records.length > 0 ? records[0] : null;
}

/**
 * Validates the world document: the structures players have built.
 *
 * The client never writes this directly. `lf_save_world` accepts only the structures the
 * authoritative server has already accepted through the build transaction, so this validator's
 * job is bounds and referential sanity, not trust.
 */
function validateWorld(raw) {
    if (!raw || typeof raw !== 'object') {
        return fail('invalid_payload', 'payload must be a JSON object');
    }
    if (!isSafeId(raw.idempotencyKey)) {
        return fail('invalid_idempotency_key', 'idempotencyKey must match [A-Za-z0-9_-]{1,40}');
    }
    if (!isIntegerInRange(raw.seq, 1, 2147483647)) {
        return fail('invalid_seq', 'seq must be a positive integer');
    }
    if (!raw.structures || Object.prototype.toString.call(raw.structures) !== '[object Array]') {
        return fail('invalid_structures', 'structures must be an array');
    }
    if (raw.structures.length > MAX_STRUCTURES) {
        return fail('structures_too_large', 'structures exceeds ' + MAX_STRUCTURES + ' entries');
    }

    var structures = [];
    for (var i = 0; i < raw.structures.length; i++) {
        var s = raw.structures[i];
        if (!s || typeof s !== 'object') {
            return fail('invalid_structure', 'structure ' + i + ' is not an object');
        }
        if (!isSafeId(s.id)) {
            return fail('invalid_structure_id', 'structure ' + i + ' has an invalid id');
        }
        // The owner id is the settlement permission key. An empty owner would make a building
        // unclaimable, so it is rejected here rather than persisted and debugged later.
        if (!isSafeId(s.ownerId)) {
            return fail('invalid_owner_id', 'structure ' + i + ' has an invalid ownerId');
        }
        if (!s.position || typeof s.position !== 'object' ||
            !isFiniteNumber(s.position.x) || !isFiniteNumber(s.position.y) || !isFiniteNumber(s.position.z)) {
            return fail('invalid_structure_position', 'structure ' + i + ' position must be {x,y,z} numbers');
        }
        if (Math.abs(s.position.x) > MAX_COORD || Math.abs(s.position.y) > MAX_COORD ||
            Math.abs(s.position.z) > MAX_COORD) {
            return fail('structure_out_of_bounds', 'structure ' + i + ' is outside the world guard rail');
        }
        if (!isFiniteNumber(s.yaw) || Math.abs(s.yaw) > 360.0) {
            return fail('invalid_structure_yaw', 'structure ' + i + ' yaw must be within +/-360');
        }
        if (typeof s.founderName !== 'string' || s.founderName.length > MAX_NAME) {
            return fail('invalid_founder_name', 'structure ' + i + ' founderName is invalid');
        }
        structures.push({
            id: s.id,
            ownerId: s.ownerId,
            founderName: s.founderName,
            position: { x: s.position.x, y: s.position.y, z: s.position.z },
            yaw: s.yaw
        });
    }

    // Optional settlement records (KI-020). Older documents have no settlements array, so an
    // absent field means "none stored" and the client falls back to deriving settlements from
    // structures exactly as before.
    var settlements = [];
    if (raw.settlements !== undefined) {
        if (Object.prototype.toString.call(raw.settlements) !== '[object Array]') {
            return fail('invalid_settlements', 'settlements must be an array');
        }
        if (raw.settlements.length > MAX_SETTLEMENTS) {
            return fail('settlements_too_large', 'settlements exceeds ' + MAX_SETTLEMENTS + ' entries');
        }
        for (var j = 0; j < raw.settlements.length; j++) {
            var st = raw.settlements[j];
            if (!st || typeof st !== 'object') {
                return fail('invalid_settlement', 'settlement ' + j + ' is not an object');
            }
            if (!isSafeId(st.id)) {
                return fail('invalid_settlement_id', 'settlement ' + j + ' has an invalid id');
            }
            if (!isSafeId(st.ownerId)) {
                return fail('invalid_settlement_owner_id', 'settlement ' + j + ' has an invalid ownerId');
            }
            if (typeof st.founderName !== 'string' || st.founderName.length > MAX_NAME) {
                return fail('invalid_settlement_founder_name', 'settlement ' + j + ' founderName is invalid');
            }
            if (!st.anchor || typeof st.anchor !== 'object' ||
                !isFiniteNumber(st.anchor.x) || !isFiniteNumber(st.anchor.y) || !isFiniteNumber(st.anchor.z)) {
                return fail('invalid_settlement_anchor', 'settlement ' + j + ' anchor must be {x,y,z} numbers');
            }
            if (Math.abs(st.anchor.x) > MAX_COORD || Math.abs(st.anchor.y) > MAX_COORD || Math.abs(st.anchor.z) > MAX_COORD) {
                return fail('settlement_out_of_bounds', 'settlement ' + j + ' is outside the world guard rail');
            }
            settlements.push({
                id: st.id,
                ownerId: st.ownerId,
                founderName: st.founderName,
                anchor: { x: st.anchor.x, y: st.anchor.y, z: st.anchor.z }
            });
        }
    }

    // Optional persisted scheduler state of the dynamic world events (Aether Bloom / Salvage
    // Rush). Older documents have no worldEvent field: that means "no event active, use the
    // default schedule". The server decides what runs; this is only a bounded snapshot.
    var worldEvent = { kind: 'none', remaining: 0, nextIn: 0, nextIsSalvage: false };
    if (raw.worldEvent !== undefined) {
        var ev = raw.worldEvent;
        if (!ev || typeof ev !== 'object') {
            return fail('invalid_world_event', 'worldEvent must be an object');
        }
        if (ev.kind !== 'none' && ev.kind !== 'bloom' && ev.kind !== 'salvage') {
            return fail('invalid_world_event_kind', 'worldEvent.kind must be none, bloom or salvage');
        }
        var evRemaining = ev.remaining === undefined ? 0 : ev.remaining;
        var evNextIn = ev.nextIn === undefined ? 0 : ev.nextIn;
        var evNextSalvage = ev.nextIsSalvage === undefined ? false : ev.nextIsSalvage;
        if (!isFiniteNumber(evRemaining) || evRemaining < 0 || evRemaining > 3600) {
            return fail('invalid_world_event_remaining', 'worldEvent.remaining must be 0..3600 seconds');
        }
        if (!isFiniteNumber(evNextIn) || evNextIn < 0 || evNextIn > 86400) {
            return fail('invalid_world_event_next_in', 'worldEvent.nextIn must be 0..86400 seconds');
        }
        if (typeof evNextSalvage !== 'boolean') {
            return fail('invalid_world_event_next_is_salvage', 'worldEvent.nextIsSalvage must be a boolean');
        }
        worldEvent = { kind: ev.kind, remaining: evRemaining, nextIn: evNextIn, nextIsSalvage: evNextSalvage };
    }

    return {
        ok: true,
        value: {
            idempotencyKey: raw.idempotencyKey,
            seq: raw.seq,
            structures: structures,
            settlements: settlements,
            worldEvent: worldEvent
        }
    };
}

/**
 * lf_save_world
 * Body: { idempotencyKey, seq, structures: [...] }. Returns { ok, seq, applied, duplicate }.
 *
 * Same durability rules as a character save — monotonic seq, idempotent replay, compare-and-swap
 * on the storage version — because a world document that can be rolled back or half-written is
 * just as damaging as a character one.
 */
var saveWorld = function (ctx, logger, nk, payload) {
    if (!isWorldServerAccount(ctx, nk)) {
        logger.warn('lf_save_world refused for user %s: not the world server account', ctx.userId);
        return JSON.stringify(fail('forbidden', 'only the world server may write the world document'));
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }

    var check = validateWorld(parsed);
    if (!check.ok) {
        logger.warn('lf_save_world rejected for user %s: %s', ctx.userId, check.error);
        return JSON.stringify(check);
    }
    var doc = check.value;

    var existingRecords = nk.storageRead([{
        collection: WORLD_COLLECTION,
        key: WORLD_KEY,
        userId: SYSTEM_USER_ID
    }]);
    var existing = existingRecords.length > 0 ? existingRecords[0] : null;

    if (existing) {
        var prev = existing.value || {};
        if (prev.idempotencyKey === doc.idempotencyKey) {
            return JSON.stringify({ ok: true, applied: false, duplicate: true, seq: prev.seq });
        }
        if (typeof prev.seq === 'number' && doc.seq <= prev.seq) {
            logger.warn('lf_save_world stale seq: got %d, stored %d', doc.seq, prev.seq);
            return JSON.stringify(fail('stale_sequence', 'seq must increase (' + prev.seq + ' stored, ' + doc.seq + ' sent)'));
        }
    }

    var write = {
        collection: WORLD_COLLECTION,
        key: WORLD_KEY,
        userId: SYSTEM_USER_ID,
        value: {
            idempotencyKey: doc.idempotencyKey,
            seq: doc.seq,
            structures: doc.structures,
            settlements: doc.settlements || [],
            worldEvent: doc.worldEvent || { kind: 'none', remaining: 0, nextIn: 0, nextIsSalvage: false },
            updatedAt: Math.floor(Date.now() / 1000)
        },
        permissionRead: 2, // server-only: world state is not client-readable
        permissionWrite: 0
    };
    write.version = existing ? existing.version : '*';

    try {
        nk.storageWrite([write]);
    } catch (e) {
        logger.warn('lf_save_world conflict: %s', e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }

    return JSON.stringify({ ok: true, applied: true, duplicate: false, seq: doc.seq });
};

/**
 * lf_load_world
 * Body: {}. Returns { ok, found, structures: [...], seq }.
 */
var loadWorld = function (ctx, logger, nk, payload) {
    if (!isWorldServerAccount(ctx, nk)) {
        logger.warn('lf_load_world refused for user %s: not the world server account', ctx.userId);
        return JSON.stringify(fail('forbidden', 'only the world server may read the world document'));
    }
    var records = nk.storageRead([{
        collection: WORLD_COLLECTION,
        key: WORLD_KEY,
        userId: SYSTEM_USER_ID
    }]);
    if (records.length === 0) {
        return JSON.stringify({
            ok: true, found: false, structures: [],
            worldEvent: { kind: 'none', remaining: 0, nextIn: 0, nextIsSalvage: false }
        });
    }
    var value = records[0].value || {};
    return JSON.stringify({
        ok: true,
        found: true,
        seq: typeof value.seq === 'number' ? value.seq : 0,
        structures: value.structures || [],
        settlements: value.settlements || [],
        worldEvent: value.worldEvent || { kind: 'none', remaining: 0, nextIn: 0, nextIsSalvage: false }
    });
};

/**
 * lf_save_character
 * Body: the validated shape above. Returns { ok, seq, applied }.
 */
var saveCharacter = function (ctx, logger, nk, payload) {
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }

    var check = validatePayload(parsed);
    if (!check.ok) {
        logger.warn('lf_save_character rejected for user %s: %s', ctx.userId, check.error);
        return JSON.stringify(check);
    }
    var doc = check.value;

    var existing = readCharacter(nk, ctx.userId, doc.characterId);

    if (existing) {
        var prev = existing.value || {};

        // Idempotent replay: the mutation was already applied, so report success without
        // applying it again. This is the duplication guard.
        if (prev.idempotencyKey === doc.idempotencyKey) {
            return JSON.stringify({ ok: true, applied: false, duplicate: true, seq: prev.seq });
        }
        // Reject rollback / reordering attempts.
        if (typeof prev.seq === 'number' && doc.seq <= prev.seq) {
            logger.warn('lf_save_character stale seq for %s: got %d, stored %d', doc.characterId, doc.seq, prev.seq);
            return JSON.stringify(fail('stale_sequence', 'seq must increase (' + prev.seq + ' stored, ' + doc.seq + ' sent)'));
        }
        // Economy guard: lf_trade_offer/accept/cancel and lf_transfer_credits mutate credits and
        // inventory server-side WITHOUT advancing seq (they are not saves). A save built from
        // the pre-trade balance would otherwise pass the seq check and silently write the
        // escrowed credits back (observed 2026-12-28: an offer of 1 escrowed, the next autosave
        // restored the pre-offer balance, and accept then credited the partner +1 -> a credit
        // created from nothing). Saves must carry the economyRevision they were built from; a
        // mismatch means the caller reloads and retries from the stored values.
        var prevEconomyRevision = isIntegerInRange(prev.economyRevision, 0, 2147483647) ? prev.economyRevision : 0;
        if (doc.economyRevision !== prevEconomyRevision) {
            logger.warn('lf_save_character economy_conflict for %s: doc rev %d, stored rev %d',
                doc.characterId, doc.economyRevision, prevEconomyRevision);
            return JSON.stringify(fail('economy_conflict',
                'balance or inventory changed since this save was built (stored revision ' + prevEconomyRevision +
                ', save had ' + doc.economyRevision + '); reload and retry'));
        }
    }

    var record = {
        characterId: doc.characterId,
        idempotencyKey: doc.idempotencyKey,
        seq: doc.seq,
        economyRevision: doc.economyRevision,
        name: doc.name,
        level: doc.level,
        xp: doc.xp,
        credits: doc.credits,
        hasScanner: doc.hasScanner,
        position: doc.position,
        inventory: doc.inventory,
        discoveries: doc.discoveries,
        missions: doc.missions,
        updatedAt: Math.floor(Date.now() / 1000)
    };

    var write = {
        collection: COLLECTION,
        key: doc.characterId,
        userId: ctx.userId,
        value: record,
        permissionRead: 1, // server + owner read
        permissionWrite: 0 // server-only write
    };
    // Compare-and-swap: on an update we must present the version we based the decision on.
    write.version = existing ? existing.version : '*';

    try {
        nk.storageWrite([write]);
    } catch (e) {
        // Version conflict = a concurrent save won the race. The caller retries with a new seq.
        logger.warn('lf_save_character conflict for %s: %s', doc.characterId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }

    audit(logger, nk, ctx.userId, doc.characterId, doc.seq, 'save');
    return JSON.stringify({ ok: true, applied: true, duplicate: false, seq: doc.seq });
};

/**
 * lf_load_character
 * Body: { "characterId": "..." }. Returns { ok, found, character }.
 */
var loadCharacter = function (ctx, logger, nk, payload) {
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || !isSafeId(parsed.characterId)) {
        return JSON.stringify(fail('invalid_character_id', 'characterId must match [A-Za-z0-9_-]{1,40}'));
    }

    var existing = readCharacter(nk, ctx.userId, parsed.characterId);
    if (!existing) {
        return JSON.stringify({ ok: true, found: false });
    }
    return JSON.stringify({ ok: true, found: true, character: existing.value });
};

/**
 * Reads every character record belonging to one account.
 *
 * The JavaScript runtime's storageList has returned either the object array or a
 * { objects, cursor } page depending on the version; accept both and follow the cursor.
 * Callers always pass their own ctx.userId, so this can never read another account's rows.
 */
function listCharacterObjects(nk, userId) {
    var objects = [];
    var cursor = '';
    for (var page = 0; page < 16; page++) {
        var result = nk.storageList(userId, COLLECTION, 100, cursor);
        var batch = Array.isArray(result) ? result : (result && Array.isArray(result.objects) ? result.objects : []);
        objects = objects.concat(batch);
        cursor = (!Array.isArray(result) && result && typeof result.cursor === 'string') ? result.cursor : '';
        if (!cursor) {
            break;
        }
    }
    return objects;
}

/**
 * lf_list_characters
 * Body: ignored (may be empty). Returns { ok, characters: [{ characterId, name, level, xp, seq, updatedAt }] }
 * for the calling account only. No inventories or positions are included: this is the
 * character-selection summary, not the save document.
 */
var listCharacters = function (ctx, logger, nk, payload) {
    var objects = listCharacterObjects(nk, ctx.userId);
    var summaries = [];
    for (var i = 0; i < objects.length; i++) {
        var value = objects[i] && objects[i].value;
        if (!value || !isSafeId(value.characterId)) {
            continue;
        }
        summaries.push({
            characterId: value.characterId,
            name: typeof value.name === 'string' ? value.name : value.characterId,
            level: isIntegerInRange(value.level, 1, MAX_LEVEL) ? value.level : 1,
            xp: isIntegerInRange(value.xp, 0, MAX_XP) ? value.xp : 0,
            seq: isIntegerInRange(value.seq, 0, 2147483647) ? value.seq : 0,
            updatedAt: isIntegerInRange(value.updatedAt, 0, 9999999999) ? value.updatedAt : 0
        });
    }
    summaries.sort(function (a, b) { return b.updatedAt - a.updatedAt; });
    return JSON.stringify({ ok: true, characters: summaries });
};

/**
 * lf_create_character
 * Body: { "name": "..." }. Creates a fresh starter character for the calling account and
 * returns { ok, character }. The server chooses the id (never the client) and enforces a
 * per-account cap and unique display names (case-insensitive).
 */
var createCharacter = function (ctx, logger, nk, payload) {
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object') {
        return JSON.stringify(fail('invalid_payload', 'payload must be a JSON object'));
    }
    var name = typeof parsed.name === 'string' ? parsed.name.trim() : '';
    if (name.length < MIN_NAME || name.length > MAX_NAME) {
        return JSON.stringify(fail('invalid_name', 'name must be 1-' + MAX_NAME + ' characters'));
    }
    if (/[\u0000-\u001f\u007f]/.test(name)) {
        return JSON.stringify(fail('invalid_name', 'name must not contain control characters'));
    }

    var objects = listCharacterObjects(nk, ctx.userId);
    if (objects.length >= MAX_CHARACTERS) {
        return JSON.stringify(fail('too_many_characters', 'an account may own at most ' + MAX_CHARACTERS + ' characters'));
    }
    var lower = name.toLowerCase();
    for (var i = 0; i < objects.length; i++) {
        var other = objects[i] && objects[i].value;
        if (other && typeof other.name === 'string' && other.name.toLowerCase() === lower) {
            return JSON.stringify(fail('name_taken', 'a character with that name already exists'));
        }
    }

    var characterId = '';
    for (var attempt = 0; attempt < 8 && !characterId; attempt++) {
        var candidate = 'char_' + randomHex(12);
        if (!readCharacter(nk, ctx.userId, candidate)) {
            characterId = candidate;
        }
    }
    if (!characterId) {
        return JSON.stringify(fail('id_unavailable', 'could not allocate a character id; retry'));
    }

    var record = {
        characterId: characterId,
        idempotencyKey: 'create_' + randomHex(16),
        seq: 1,
        name: name,
        level: 1,
        xp: 0,
        credits: 0,
        hasScanner: false,
        position: { x: 0, y: 0, z: 250 },
        inventory: [],
        discoveries: [],
        updatedAt: Math.floor(Date.now() / 1000)
    };
    try {
        nk.storageWrite([{
            collection: COLLECTION,
            key: characterId,
            userId: ctx.userId,
            value: record,
            permissionRead: 1,
            permissionWrite: 0,
            version: '*'
        }]);
    } catch (e) {
        logger.warn('lf_create_character conflict for %s: %s', characterId, e);
        return JSON.stringify(fail('conflict', 'character id collision; retry'));
    }
    audit(logger, nk, ctx.userId, characterId, 1, 'create');
    return JSON.stringify({ ok: true, character: record });
};

/** lf_health - liveness + module identity, used by the smoke tests and ops checks. */
var health = function (ctx, logger, nk, payload) {
    return JSON.stringify({
        ok: true,
        module: 'livingfrontier-persistence',
        version: 10,
        collection: COLLECTION,
        ledger: LEDGER_COLLECTION,
        trades: TRADE_COLLECTION,
        market: MARKET_COLLECTION,
        marketRpc: true,
        guilds: GUILD_COLLECTION,
        guildRpc: true,
        chat: CHAT_COLLECTION,
        chatModeration: true
    });
};

function readChatArchive(nk) {
    var records = nk.storageRead([{
        collection: CHAT_COLLECTION,
        key: CHAT_KEY,
        userId: SYSTEM_USER_ID
    }]);
    return records.length > 0 ? records[0] : null;
}

/**
 * lf_chat_load
 * Body: { limit?: 1..200 }. Returns { ok, found, seq, messages: [{seq, speaker, text, at}] }.
 * Only the game server's account may read the archive; the relay replicates the recent lines to
 * clients exactly as it does for live chat.
 */
var chatLoad = function (ctx, logger, nk, payload) {
    if (!isWorldServerAccount(ctx, nk)) {
        return JSON.stringify(fail('forbidden', 'only the world server may read the chat archive'));
    }
    var limit = MAX_CHAT_MESSAGES;
    if (payload) {
        var parsed = null;
        try { parsed = JSON.parse(payload); } catch (e) { parsed = null; }
        if (parsed && typeof parsed === 'object' && parsed.limit !== undefined) {
            if (!isIntegerInRange(parsed.limit, 1, MAX_CHAT_MESSAGES)) {
                return JSON.stringify(fail('invalid_limit', 'limit must be an integer in [1, ' + MAX_CHAT_MESSAGES + ']'));
            }
            limit = parsed.limit;
        }
    }
    var record = readChatArchive(nk);
    if (!record) {
        return JSON.stringify({ ok: true, found: false, seq: 0, messages: [] });
    }
    var value = record.value || {};
    var messages = Array.isArray(value.messages) ? value.messages : [];
    if (messages.length > limit) {
        messages = messages.slice(messages.length - limit);
    }
    return JSON.stringify({
        ok: true,
        found: true,
        seq: typeof value.seq === 'number' ? value.seq : 0,
        messages: messages
    });
};

/**
 * lf_chat_append
 * Body: { speaker, text }. Appends one line to the bounded archive (FIFO, max 200) and returns
 * { ok, seq, count }. The text is the relay's already-validated message; the backend re-checks
 * shape and length so a buggy/malicious caller cannot store control characters or unbounded text.
 */
var chatAppend = function (ctx, logger, nk, payload) {
    if (!isWorldServerAccount(ctx, nk)) {
        return JSON.stringify(fail('forbidden', 'only the world server may append to the chat archive'));
    }
    var parsed;
    try { parsed = JSON.parse(payload); } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object') {
        return JSON.stringify(fail('invalid_payload', 'payload must be a JSON object'));
    }
    if (typeof parsed.speaker !== 'string' || parsed.speaker.trim().length < 1 || parsed.speaker.length > MAX_CHAT_SPEAKER) {
        return JSON.stringify(fail('invalid_chat_speaker', 'speaker must be 1-' + MAX_CHAT_SPEAKER + ' characters'));
    }
    if (typeof parsed.text !== 'string' || parsed.text.trim().length < 1 || parsed.text.length > MAX_CHAT_TEXT) {
        return JSON.stringify(fail('invalid_chat_text', 'text must be 1-' + MAX_CHAT_TEXT + ' characters'));
    }
    if (/[\u0000-\u001f\u007f]/.test(parsed.text) || /[\u0000-\u001f\u007f]/.test(parsed.speaker)) {
        return JSON.stringify(fail('invalid_chat_control', 'speaker and text must not contain control characters'));
    }

    var existing = readChatArchive(nk);
    var value = existing && existing.value ? existing.value : {};
    var messages = Array.isArray(value.messages) ? value.messages.slice() : [];
    var seq = (typeof value.seq === 'number' ? value.seq : 0) + 1;
    messages.push({
        seq: seq,
        speaker: parsed.speaker,
        text: parsed.text,
        at: Math.floor(Date.now() / 1000)
    });
    if (messages.length > MAX_CHAT_MESSAGES) {
        messages = messages.slice(messages.length - MAX_CHAT_MESSAGES);
    }
    try {
        nk.storageWrite([{
            collection: CHAT_COLLECTION,
            key: CHAT_KEY,
            userId: SYSTEM_USER_ID,
            value: { seq: seq, messages: messages },
            permissionRead: 1,
            permissionWrite: 0,
            version: existing ? existing.version : '*'
        }]);
    } catch (e) {
        logger.warn('lf_chat_append conflict: %s', e);
        return JSON.stringify(fail('conflict', 'concurrent chat archive write; retry'));
    }
    return JSON.stringify({ ok: true, seq: seq, count: messages.length });
};

/**
 * lf_chat_delete
 * Body: { seq: positive integer }. Removes ONE archived line by its sequence number. The
 * archive's monotonic seq counter is deliberately NOT lowered: the next append keeps counting
 * up, so a deleted sequence number can never be reissued to a different message (the relay's
 * AcceptedCount and clients rely on seq being monotonic). Returns { ok, removed, seq, count };
 * removing a seq that is already gone (or never existed) answers ok with removed:false.
 * Only the game server's account may moderate the archive; normal players are refused.
 */
var chatDelete = function (ctx, logger, nk, payload) {
    if (!isWorldServerAccount(ctx, nk)) {
        return JSON.stringify(fail('forbidden', 'only the world server may moderate the chat archive'));
    }
    var parsed;
    try { parsed = JSON.parse(payload); } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object') {
        return JSON.stringify(fail('invalid_payload', 'payload must be a JSON object'));
    }
    if (!isIntegerInRange(parsed.seq, 1, 1000000000)) {
        return JSON.stringify(fail('invalid_chat_seq', 'seq must be a positive integer'));
    }
    var existing = readChatArchive(nk);
    var value = existing && existing.value ? existing.value : {};
    var messages = Array.isArray(value.messages) ? value.messages.slice() : [];
    var seq = typeof value.seq === 'number' ? value.seq : 0;
    var index = -1;
    for (var i = 0; i < messages.length; i++) {
        if (messages[i] && messages[i].seq === parsed.seq) { index = i; break; }
    }
    if (index < 0) {
        return JSON.stringify({ ok: true, removed: false, seq: seq, count: messages.length });
    }
    messages.splice(index, 1);
    try {
        nk.storageWrite([{
            collection: CHAT_COLLECTION,
            key: CHAT_KEY,
            userId: SYSTEM_USER_ID,
            value: { seq: seq, messages: messages },
            permissionRead: 1,
            permissionWrite: 0,
            version: existing ? existing.version : '*'
        }]);
    } catch (e) {
        logger.warn('lf_chat_delete conflict: %s', e);
        return JSON.stringify(fail('conflict', 'concurrent chat archive write; retry'));
    }
    logger.info('lf_chat_delete removed seq %d from the chat archive (%d line(s) left)', parsed.seq, messages.length);
    return JSON.stringify({ ok: true, removed: true, seq: seq, count: messages.length });
};

// ---------------------------------------------------------------------------------------------
// Economy RPC rate limit (2026-12-30)
//
// Chat has had a per-speaker rate limit since it shipped; the economy RPCs (transfer, trade,
// market) did not. A fixed-window counter per account bounds bursts: 120 requests per 60 s
// across all of them. The guild-mutating RPCs (create/join/leave/kick) share the same bucket
// (added 2026-12-30); guild reads (info/list/my) stay unlimited.
//
// The counter lives in Nakama storage (collection `lf_ratelimit`, key = the account id) rather
// than in module memory: Nakama's JS runtime freezes module-level bindings AND runs a pool of
// VMs, so an in-memory counter is neither writable nor shared. Storage is node-independent and
// survives restarts. The write is best-effort (a CAS conflict on a concurrent call is ignored -
// the limiter fails open rather than blocking a legitimate request), and over-limit calls do not
// write at all.
// ---------------------------------------------------------------------------------------------

var ECONOMY_RATE_LIMIT = 120;
var ECONOMY_RATE_WINDOW_MS = 60000;
var ECONOMY_RATE_COLLECTION = 'lf_ratelimit';

function economyRateLimited(ctx, logger, nk, rpcName) {
    if (!ctx || !ctx.userId) {
        return false;
    }
    var nowMs = Date.now();
    var rec = null;
    try {
        var records = nk.storageRead([{
            collection: ECONOMY_RATE_COLLECTION,
            key: ctx.userId,
            userId: ctx.userId
        }]);
        rec = records.length > 0 ? records[0] : null;
    } catch (e) {
        logger.warn('lf rate limit read failed for %s: %s (failing open)', ctx.userId, e);
        return false;
    }

    var windowStart = rec && rec.value && typeof rec.value.windowStart === 'number' ? rec.value.windowStart : 0;
    var count = rec && rec.value && typeof rec.value.count === 'number' ? rec.value.count : 0;
    if (!windowStart || nowMs - windowStart >= ECONOMY_RATE_WINDOW_MS || nowMs < windowStart) {
        windowStart = nowMs;
        count = 0;
    }
    count += 1;
    if (count > ECONOMY_RATE_LIMIT) {
        if (count === ECONOMY_RATE_LIMIT + 1) {
            logger.warn('lf rate limit hit: %s by %s (%d economy requests within %d ms)',
                rpcName, ctx.userId, count, ECONOMY_RATE_WINDOW_MS);
        }
        return true;
    }

    try {
        nk.storageWrite([{
            collection: ECONOMY_RATE_COLLECTION,
            key: ctx.userId,
            userId: ctx.userId,
            value: { windowStart: windowStart, count: count },
            version: rec ? rec.version : '*',
            permissionRead: 1,
            permissionWrite: 0
        }]);
    } catch (e) {
        // A concurrent economy call from the same account bumped the bucket first: fail open.
    }
    return false;
}

function rateLimitedResponse() {
    return JSON.stringify(fail('rate_limited', 'too many economy requests; retry shortly'));
}

/**
 * lf_transfer_credits
 * Body: { fromCharacterId, toCharacterId, amount, idempotencyKey }
 *
 * Moves credits between two characters owned by the *same* account. Cross-account trading needs a
 * two-party handshake (an escrow record both sides confirm) and is deliberately not faked here:
 * a one-sided RPC that could debit another player is a griefing and duplication vector.
 *
 * Atomicity: Nakama applies a storageWrite batch as one transaction, and each record is written
 * with the version we read. So either both balances move or neither does — a concurrent writer
 * makes the whole batch fail rather than half-apply.
 */
var transferCredits = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_transfer_credits')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object') {
        return JSON.stringify(fail('invalid_payload', 'payload must be a JSON object'));
    }
    if (!isSafeId(parsed.fromCharacterId) || !isSafeId(parsed.toCharacterId)) {
        return JSON.stringify(fail('invalid_character_id', 'both character ids must match [A-Za-z0-9_-]{1,40}'));
    }
    if (parsed.fromCharacterId === parsed.toCharacterId) {
        return JSON.stringify(fail('same_character', 'source and destination must differ'));
    }
    if (!isIntegerInRange(parsed.amount, 1, MAX_CREDITS)) {
        return JSON.stringify(fail('invalid_amount', 'amount must be a positive integer'));
    }
    if (!isSafeId(parsed.idempotencyKey)) {
        return JSON.stringify(fail('invalid_idempotency_key', 'idempotencyKey must match [A-Za-z0-9_-]{1,40}'));
    }

    // Idempotent replay: the ledger record is written in the same transaction as the balances,
    // so "already applied" and "remember that it was applied" cannot disagree.
    var ledgerKey = 'xfer_' + parsed.idempotencyKey;
    var prior = nk.storageRead([{
        collection: LEDGER_COLLECTION,
        key: ledgerKey,
        userId: ctx.userId
    }]);
    if (prior.length > 0) {
        return JSON.stringify({
            ok: true,
            applied: false,
            duplicate: true,
            amount: prior[0].value.amount
        });
    }

    var fromRec = readCharacter(nk, ctx.userId, parsed.fromCharacterId);
    var toRec = readCharacter(nk, ctx.userId, parsed.toCharacterId);
    if (!fromRec || !toRec) {
        return JSON.stringify(fail('character_not_found', 'both characters must exist and belong to this account'));
    }

    var fromValue = fromRec.value || {};
    var toValue = toRec.value || {};
    var fromBalance = typeof fromValue.credits === 'number' ? fromValue.credits : 0;
    var toBalance = typeof toValue.credits === 'number' ? toValue.credits : 0;

    if (fromBalance < parsed.amount) {
        return JSON.stringify(fail('insufficient_credits',
            'balance ' + fromBalance + ' is below the requested ' + parsed.amount));
    }

    fromValue.credits = fromBalance - parsed.amount;
    toValue.credits = toBalance + parsed.amount;
    fromValue.economyRevision = nextEconomyRevision(fromValue);
    toValue.economyRevision = nextEconomyRevision(toValue);
    fromValue.updatedAt = Math.floor(Date.now() / 1000);
    toValue.updatedAt = fromValue.updatedAt;

    try {
        nk.storageWrite([
            {
                collection: COLLECTION, key: parsed.fromCharacterId, userId: ctx.userId,
                value: fromValue, version: fromRec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: COLLECTION, key: parsed.toCharacterId, userId: ctx.userId,
                value: toValue, version: toRec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: LEDGER_COLLECTION, key: ledgerKey, userId: ctx.userId,
                value: {
                    from: parsed.fromCharacterId,
                    to: parsed.toCharacterId,
                    amount: parsed.amount,
                    at: fromValue.updatedAt
                },
                version: '*', permissionRead: 1, permissionWrite: 0
            }
        ]);
    } catch (e) {
        logger.warn('lf_transfer_credits failed for %s: %s', parsed.fromCharacterId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }

    audit(logger, nk, ctx.userId, parsed.fromCharacterId, -1, 'transfer_out:' + parsed.amount);
    audit(logger, nk, ctx.userId, parsed.toCharacterId, -1, 'transfer_in:' + parsed.amount);
    return JSON.stringify({
        ok: true,
        applied: true,
        duplicate: false,
        fromBalance: fromValue.credits,
        toBalance: toValue.credits
    });
};

// ---------------------------------------------------------------------------------------------
// Two-party trading escrow
//
// lf_transfer_credits only moves credits between characters on ONE account. Trading between two
// players needs both sides to agree: a one-sided RPC that could debit another player would be a
// griefing and duplication vector. This is a hold-and-confirm escrow:
//
//   lf_trade_offer   A's offered credits are taken out of A's balance immediately (held in the
//                    trade record) and the offer is written as `pending`.
//   lf_trade_accept  Only the named counterparty may accept. One atomic batch debits what B
//                    promised, pays A, releases the escrow to B and marks the trade accepted.
//   lf_trade_cancel  Either party may withdraw a pending offer, refunding A's escrow.
//
// Every record is written with the version read at the start of the call, so two concurrent
// accepts cannot both succeed and no half-applied trade is possible.
// ---------------------------------------------------------------------------------------------

function readTrade(nk, ownerUserId, tradeId) {
    var records = nk.storageRead([{
        collection: TRADE_COLLECTION,
        key: tradeId,
        userId: ownerUserId
    }]);
    return records.length > 0 ? records[0] : null;
}

/**
 * The economy fields (credits, inventory) are also changed by trade and transfer RPCs.
 * Bumping this revision on every such change makes any save built from the old balance fail
 * with economy_conflict (see saveCharacter) instead of overwriting the change.
 */
function nextEconomyRevision(value) {
    return (isIntegerInRange(value.economyRevision, 0, 2147483646) ? value.economyRevision : 0) + 1;
}

function isValidUserId(value) {
    return typeof value === 'string' && value.length > 0 && value.length <= 64;
}

/** Validates an optional [{id, count}] list used by the trade RPCs. */
function parseTradeStacks(raw, fieldName) {
    if (raw === undefined || raw === null) {
        return { ok: true, value: [] };
    }
    if (Object.prototype.toString.call(raw) !== '[object Array]') {
        return fail('invalid_' + fieldName, fieldName + ' must be an array');
    }
    if (raw.length > MAX_INVENTORY_ENTRIES) {
        return fail('invalid_' + fieldName, fieldName + ' has too many entries');
    }
    var out = [];
    var seen = {};
    for (var i = 0; i < raw.length; i++) {
        var e = raw[i];
        if (!e || typeof e !== 'object' || !isSafeId(e.id) || !isIntegerInRange(e.count, 1, MAX_STACK)) {
            return fail('invalid_' + fieldName, fieldName + '[' + i + '] must be {id, count >= 1}');
        }
        if (seen[e.id]) {
            return fail('duplicate_item_id', fieldName + ' has duplicate id ' + e.id);
        }
        seen[e.id] = true;
        out.push({ id: e.id, count: e.count });
    }
    return { ok: true, value: out };
}

function itemCount(inv, id) {
    if (!inv) return 0;
    for (var i = 0; i < inv.length; i++) {
        if (inv[i].id === id) return inv[i].count;
    }
    return 0;
}

/** True when inv holds at least every stack in stacks. */
function hasStacks(inv, stacks) {
    for (var i = 0; i < stacks.length; i++) {
        if (itemCount(inv, stacks[i].id) < stacks[i].count) return false;
    }
    return true;
}

/** True when every stack in stacks would fit after being added (no overflow, no new slot beyond cap). */
function canAddStacks(inv, stacks) {
    for (var i = 0; i < stacks.length; i++) {
        var s = stacks[i];
        var cur = itemCount(inv, s.id);
        if (cur === 0 && inv.length >= MAX_INVENTORY_ENTRIES) return false;
        if (cur + s.count > MAX_STACK) return false;
    }
    return true;
}

/** Removes stacks from inv in place. Returns false when inv cannot cover them. */
function removeStacks(inv, stacks) {
    if (!hasStacks(inv, stacks)) return false;
    for (var i = 0; i < stacks.length; i++) {
        for (var j = 0; j < inv.length; j++) {
            if (inv[j].id === stacks[i].id) {
                inv[j].count -= stacks[i].count;
                break;
            }
        }
    }
    for (var k = inv.length - 1; k >= 0; k--) {
        if (inv[k].count <= 0) inv.splice(k, 1);
    }
    return true;
}

/** Adds stacks to inv in place. Returns false (leaving it untouched) when they would not fit. */
function addStacks(inv, stacks) {
    if (!canAddStacks(inv, stacks)) return false;
    for (var i = 0; i < stacks.length; i++) {
        var s = stacks[i];
        var found = false;
        for (var j = 0; j < inv.length; j++) {
            if (inv[j].id === s.id) {
                inv[j].count += s.count;
                found = true;
                break;
            }
        }
        if (!found) inv.push({ id: s.id, count: s.count });
    }
    return true;
}

/**
 * lf_trade_offer
 * Body: { tradeId, partnerUserId, fromCharacterId, toCharacterId, giveCredits, requestCredits }
 *
 * tradeId is the idempotency key: re-sending the same offer returns the existing trade instead
 * of escrowing a second time.
 */
var tradeOffer = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_trade_offer')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object') {
        return JSON.stringify(fail('invalid_payload', 'payload must be a JSON object'));
    }
    if (!isSafeId(parsed.tradeId)) {
        return JSON.stringify(fail('invalid_trade_id', 'tradeId must match [A-Za-z0-9_-]{1,40}'));
    }
    if (!isValidUserId(parsed.partnerUserId)) {
        return JSON.stringify(fail('invalid_partner', 'partnerUserId is required'));
    }
    if (parsed.partnerUserId === ctx.userId) {
        return JSON.stringify(fail('same_account', 'use lf_transfer_credits for characters on the same account'));
    }
    if (!isSafeId(parsed.fromCharacterId) || !isSafeId(parsed.toCharacterId)) {
        return JSON.stringify(fail('invalid_character_id', 'both character ids must match [A-Za-z0-9_-]{1,40}'));
    }
    if (!isIntegerInRange(parsed.giveCredits, 0, MAX_CREDITS) ||
        !isIntegerInRange(parsed.requestCredits, 0, MAX_CREDITS)) {
        return JSON.stringify(fail('invalid_amount', 'giveCredits and requestCredits must be integers in range'));
    }
    var giveParse = parseTradeStacks(parsed.giveItems, 'giveItems');
    if (!giveParse.ok) return JSON.stringify(giveParse);
    var reqParse = parseTradeStacks(parsed.requestItems, 'requestItems');
    if (!reqParse.ok) return JSON.stringify(reqParse);
    var giveItems = giveParse.value;
    var requestItems = reqParse.value;
    if (parsed.giveCredits < 1 && parsed.requestCredits < 1 && giveItems.length === 0 && requestItems.length === 0) {
        return JSON.stringify(fail('empty_trade', 'at least one side must be non-zero'));
    }

    // Idempotent replay: the trade key is fixed by the caller, so a retry returns the existing
    // trade rather than escrowing a second time.
    var existing = readTrade(nk, ctx.userId, parsed.tradeId);
    if (existing) {
        return JSON.stringify({
            ok: true,
            applied: false,
            duplicate: true,
            status: existing.value.status,
            tradeId: parsed.tradeId
        });
    }

    var fromRec = readCharacter(nk, ctx.userId, parsed.fromCharacterId);
    var toRec = readCharacter(nk, parsed.partnerUserId, parsed.toCharacterId);
    if (!fromRec || !toRec) {
        return JSON.stringify(fail('character_not_found', 'both characters must exist'));
    }

    var fromValue = fromRec.value || {};
    var available = typeof fromValue.credits === 'number' ? fromValue.credits : 0;
    if (available < parsed.giveCredits) {
        return JSON.stringify(fail('insufficient_credits',
            'balance ' + available + ' is below the offered ' + parsed.giveCredits));
    }
    if (!fromValue.inventory) fromValue.inventory = [];
    if (!hasStacks(fromValue.inventory, giveItems)) {
        return JSON.stringify(fail('insufficient_items', 'the offerer does not hold the offered items'));
    }
    // Take the offered items out of the offerer's pack now: they are held by the escrow record.
    if (giveItems.length > 0) removeStacks(fromValue.inventory, giveItems);

    var now = Math.floor(Date.now() / 1000);
    fromValue.credits = available - parsed.giveCredits;
    fromValue.economyRevision = nextEconomyRevision(fromValue);
    fromValue.updatedAt = now;

    var trade = {
        tradeId: parsed.tradeId,
        fromUserId: ctx.userId,
        fromCharacterId: parsed.fromCharacterId,
        partnerUserId: parsed.partnerUserId,
        toCharacterId: parsed.toCharacterId,
        giveCredits: parsed.giveCredits,
        requestCredits: parsed.requestCredits,
        giveItems: giveItems,
        requestItems: requestItems,
        status: 'pending',
        createdAt: now,
        expiresAt: now + TRADE_TTL_SECONDS
    };

    try {
        nk.storageWrite([
            {
                collection: COLLECTION, key: parsed.fromCharacterId, userId: ctx.userId,
                value: fromValue, version: fromRec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: TRADE_COLLECTION, key: parsed.tradeId, userId: ctx.userId,
                value: trade, version: '*', permissionRead: 1, permissionWrite: 0
            }
        ]);
    } catch (e) {
        logger.warn('lf_trade_offer failed for %s: %s', parsed.tradeId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }

    audit(logger, nk, ctx.userId, parsed.fromCharacterId, -1, 'trade_escrow:' + parsed.giveCredits);
    return JSON.stringify({ ok: true, applied: true, status: 'pending', tradeId: parsed.tradeId });
};

/**
 * refundExpiredTrade (T-251): returns an expired pending trade's escrow to the offerer.
 *
 * Same writes as lf_trade_cancel (character record CAS + trade record CAS, status 'expired',
 * economyRevision bump) but callable from lf_trade_accept, which used to only refuse an expired
 * offer and leave the offerer's escrowed credits/items locked until they cancelled by hand.
 * Returns { ok: true } or { ok: false, error: 'character_not_found' | 'inventory_full' | 'conflict' }.
 */
var refundExpiredTrade = function (nk, logger, actorUserId, trade, tradeRec) {
    var fromRec = readCharacter(nk, trade.fromUserId, trade.fromCharacterId);
    if (!fromRec) {
        return { ok: false, error: 'character_not_found' };
    }
    var fromValue = fromRec.value || {};
    var now = Math.floor(Date.now() / 1000);
    var giveItems = trade.giveItems || [];
    if (!fromValue.inventory) fromValue.inventory = [];
    if (!addStacks(fromValue.inventory, giveItems)) {
        return { ok: false, error: 'inventory_full' };
    }
    fromValue.credits = (typeof fromValue.credits === 'number' ? fromValue.credits : 0) + trade.giveCredits;
    fromValue.economyRevision = nextEconomyRevision(fromValue);
    fromValue.updatedAt = now;
    trade.status = 'expired';
    trade.closedAt = now;

    try {
        nk.storageWrite([
            {
                collection: COLLECTION, key: trade.fromCharacterId, userId: trade.fromUserId,
                value: fromValue, version: fromRec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: TRADE_COLLECTION, key: trade.tradeId, userId: trade.fromUserId,
                value: trade, version: tradeRec.version, permissionRead: 1, permissionWrite: 0
            }
        ]);
    } catch (e) {
        logger.warn('expired trade refund failed for %s: %s', trade.tradeId, e);
        return { ok: false, error: 'conflict' };
    }

    audit(logger, nk, actorUserId, trade.fromCharacterId, -1, 'trade_expire_refund:' + trade.giveCredits);
    return { ok: true };
};

/**
 * lf_trade_accept
 * Body: { tradeId, ownerUserId, toCharacterId }
 *
 * ownerUserId is the offerer's account id (the trade record is stored under that account).
 * Only trade.partnerUserId may accept, and only with the character the offer named.
 */
var tradeAccept = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_trade_accept')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object') {
        return JSON.stringify(fail('invalid_payload', 'payload must be a JSON object'));
    }
    if (!isSafeId(parsed.tradeId) || !isValidUserId(parsed.ownerUserId) || !isSafeId(parsed.toCharacterId)) {
        return JSON.stringify(fail('invalid_payload', 'tradeId, ownerUserId and toCharacterId are required'));
    }

    var tradeRec = readTrade(nk, parsed.ownerUserId, parsed.tradeId);
    if (!tradeRec) {
        return JSON.stringify(fail('trade_not_found', 'no such trade'));
    }
    var trade = tradeRec.value;
    if (trade.partnerUserId !== ctx.userId || trade.fromUserId !== parsed.ownerUserId) {
        return JSON.stringify(fail('not_counterparty', 'only the named counterparty may accept'));
    }
    if (trade.toCharacterId !== parsed.toCharacterId) {
        return JSON.stringify(fail('wrong_character', 'this trade is for a different character'));
    }
    if (trade.status !== 'pending') {
        return JSON.stringify(fail('trade_not_pending', 'trade is already ' + trade.status));
    }
    var now = Math.floor(Date.now() / 1000);
    if (now > trade.expiresAt) {
        // T-251 expired-offer sweep: accepting an expired offer used to only refuse, leaving the
        // offerer's escrowed credits/items locked until they noticed and cancelled by hand.
        // Refund the escrow here (same writes as lf_trade_cancel, status 'expired'); the caller
        // still gets trade_expired.
        var expiredRefund = refundExpiredTrade(nk, logger, ctx.userId, trade, tradeRec);
        if (expiredRefund.ok) {
            return JSON.stringify(fail('trade_expired', 'the offer expired; the escrow was refunded to the offerer'));
        }
        return JSON.stringify(fail('trade_expired',
            'the offer expired; the escrow could not be refunded (' + expiredRefund.error +
            ') - the offerer can cancel it to reclaim the escrow'));
    }

    var fromRec = readCharacter(nk, trade.fromUserId, trade.fromCharacterId);
    var toRec = readCharacter(nk, ctx.userId, trade.toCharacterId);
    if (!fromRec || !toRec) {
        return JSON.stringify(fail('character_not_found', 'both characters must still exist'));
    }

    var fromValue = fromRec.value || {};
    var toValue = toRec.value || {};
    var toAvailable = typeof toValue.credits === 'number' ? toValue.credits : 0;
    if (toAvailable < trade.requestCredits) {
        return JSON.stringify(fail('insufficient_credits',
            'balance ' + toAvailable + ' is below the requested ' + trade.requestCredits));
    }
    var giveItems = trade.giveItems || [];
    var requestItems = trade.requestItems || [];
    if (!fromValue.inventory) fromValue.inventory = [];
    if (!toValue.inventory) toValue.inventory = [];
    if (!hasStacks(toValue.inventory, requestItems)) {
        return JSON.stringify(fail('insufficient_items', 'the counterparty does not hold the requested items'));
    }
    if (!canAddStacks(toValue.inventory, giveItems)) {
        return JSON.stringify(fail('inventory_full', 'the counterparty cannot hold the offered items'));
    }
    if (!canAddStacks(fromValue.inventory, requestItems)) {
        return JSON.stringify(fail('inventory_full', 'the offerer cannot hold the requested items'));
    }

    fromValue.credits = (typeof fromValue.credits === 'number' ? fromValue.credits : 0) + trade.requestCredits;
    toValue.credits = toAvailable - trade.requestCredits + trade.giveCredits;
    fromValue.economyRevision = nextEconomyRevision(fromValue);
    toValue.economyRevision = nextEconomyRevision(toValue);
    if (requestItems.length > 0) removeStacks(toValue.inventory, requestItems);
    if (giveItems.length > 0) addStacks(toValue.inventory, giveItems);
    if (requestItems.length > 0) addStacks(fromValue.inventory, requestItems);
    fromValue.updatedAt = now;
    toValue.updatedAt = now;
    trade.status = 'accepted';
    trade.acceptedAt = now;

    try {
        nk.storageWrite([
            {
                collection: COLLECTION, key: trade.fromCharacterId, userId: trade.fromUserId,
                value: fromValue, version: fromRec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: COLLECTION, key: trade.toCharacterId, userId: ctx.userId,
                value: toValue, version: toRec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: TRADE_COLLECTION, key: parsed.tradeId, userId: parsed.ownerUserId,
                value: trade, version: tradeRec.version, permissionRead: 1, permissionWrite: 0
            }
        ]);
    } catch (e) {
        logger.warn('lf_trade_accept failed for %s: %s', parsed.tradeId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }

    audit(logger, nk, ctx.userId, trade.fromCharacterId, -1, 'trade_accepted:' + parsed.tradeId);
    return JSON.stringify({
        ok: true,
        applied: true,
        status: 'accepted',
        fromBalance: fromValue.credits,
        toBalance: toValue.credits
    });
};

/**
 * lf_trade_cancel
 * Body: { tradeId, ownerUserId }
 *
 * Either party may withdraw a pending offer. The escrowed credits return to the offerer.
 */
var tradeCancel = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_trade_cancel')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object' ||
        !isSafeId(parsed.tradeId) || !isValidUserId(parsed.ownerUserId)) {
        return JSON.stringify(fail('invalid_payload', 'tradeId and ownerUserId are required'));
    }

    var tradeRec = readTrade(nk, parsed.ownerUserId, parsed.tradeId);
    if (!tradeRec) {
        return JSON.stringify(fail('trade_not_found', 'no such trade'));
    }
    var trade = tradeRec.value;
    if (ctx.userId !== trade.fromUserId && ctx.userId !== trade.partnerUserId) {
        return JSON.stringify(fail('not_party', 'only a party to the trade may cancel it'));
    }
    if (trade.status !== 'pending') {
        return JSON.stringify(fail('trade_not_pending', 'trade is already ' + trade.status));
    }

    var fromRec = readCharacter(nk, trade.fromUserId, trade.fromCharacterId);
    if (!fromRec) {
        return JSON.stringify(fail('character_not_found', 'the offerer\'s character no longer exists'));
    }
    var fromValue = fromRec.value || {};
    var now = Math.floor(Date.now() / 1000);
    var giveItems = trade.giveItems || [];
    if (!fromValue.inventory) fromValue.inventory = [];
    if (!addStacks(fromValue.inventory, giveItems)) {
        return JSON.stringify(fail('inventory_full', 'the offerer cannot hold the refunded items'));
    }
    fromValue.credits = (typeof fromValue.credits === 'number' ? fromValue.credits : 0) + trade.giveCredits;
    fromValue.economyRevision = nextEconomyRevision(fromValue);
    fromValue.updatedAt = now;
    trade.status = now > trade.expiresAt ? 'expired' : 'cancelled';
    trade.closedAt = now;

    try {
        nk.storageWrite([
            {
                collection: COLLECTION, key: trade.fromCharacterId, userId: trade.fromUserId,
                value: fromValue, version: fromRec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: TRADE_COLLECTION, key: parsed.tradeId, userId: parsed.ownerUserId,
                value: trade, version: tradeRec.version, permissionRead: 1, permissionWrite: 0
            }
        ]);
    } catch (e) {
        logger.warn('lf_trade_cancel failed for %s: %s', parsed.tradeId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }

    audit(logger, nk, ctx.userId, trade.fromCharacterId, -1, 'trade_refund:' + trade.giveCredits);
    return JSON.stringify({ ok: true, applied: true, status: trade.status, refunded: trade.giveCredits });
};

// ---------------------------------------------------------------------------------------------
// Frontier Exchange: persistent player market listings
//
// Two-party trading (lf_trade_*) needs both players online at once. The market is the offline
// half of the economy: a seller lists an item stack at a price, the stack is escrowed out of
// the seller's character document immediately, and any other account can buy it later.
//
//   lf_market_list     escrow the stack from the seller's character, write an open listing
//   lf_market_browse   list open listings (cheapest first, optional itemId filter)
//   lf_market_buy      one atomic batch: buyer pays, buyer receives the stack, seller is paid
//   lf_market_cancel   seller withdraws an open listing and gets the stack back
//   lf_market_my_listings  the caller's own listings (open and closed), newest first
//
// Integrity rules (same as trading, Documentation/SECURITY.md):
//   - a listingId is the idempotency key: re-sending it returns the existing listing
//   - items are removed from the seller's inventory at list time (no double-sell)
//   - buys are compare-and-swap on the listing, buyer and seller records: two concurrent
//     buyers cannot both win, and a half-applied purchase is impossible
//   - every mutation bumps economyRevision on the affected characters, so a save built from
//     the pre-trade document is refused with economy_conflict (KI-034 money-creation guard)
//   - only the seller account may cancel; nobody may buy their own listing
// ---------------------------------------------------------------------------------------------

var MARKET_COLLECTION = 'lf_market';
/** How many listing records browse reads in one call (Nakama runtime storageList cap is 100). */
var MARKET_SCAN_LIMIT = 100;
var MAX_MARKET_BROWSE = 50;

function storageListToArray(res) {
    if (!res) return [];
    if (Object.prototype.toString.call(res) === '[object Array]') return res;
    if (Object.prototype.toString.call(res.objects) === '[object Array]') return res.objects;
    if (Object.prototype.toString.call(res.Objects) === '[object Array]') return res.Objects;
    return [];
}

function readListing(nk, sellerUserId, listingId) {
    var records = nk.storageRead([{
        collection: MARKET_COLLECTION,
        key: listingId,
        userId: sellerUserId
    }]);
    return records.length > 0 ? records[0] : null;
}

function publicListing(v, ownerUserId) {
    return {
        listingId: v.listingId,
        sellerUserId: v.sellerUserId || ownerUserId,
        sellerCharacterId: v.sellerCharacterId,
        itemId: v.itemId,
        count: v.count,
        price: v.price,
        status: v.status,
        createdAt: v.createdAt || 0
    };
}

/**
 * lf_market_list
 * Body: { listingId, characterId, itemId, count, price }
 * listingId is the idempotency key: a replay returns the existing listing instead of escrowing twice.
 */
var marketList = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_market_list')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object') {
        return JSON.stringify(fail('invalid_payload', 'payload must be a JSON object'));
    }
    if (!isSafeId(parsed.listingId)) {
        return JSON.stringify(fail('invalid_listing_id', 'listingId must match [A-Za-z0-9_-]{1,40}'));
    }
    if (!isSafeId(parsed.characterId)) {
        return JSON.stringify(fail('invalid_character_id', 'characterId must match [A-Za-z0-9_-]{1,40}'));
    }
    if (!isSafeId(parsed.itemId)) {
        return JSON.stringify(fail('invalid_item_id', 'itemId must match [A-Za-z0-9_-]{1,40}'));
    }
    if (!isIntegerInRange(parsed.count, 1, MAX_STACK)) {
        return JSON.stringify(fail('invalid_count', 'count must be an integer in [1, ' + MAX_STACK + ']'));
    }
    if (!isIntegerInRange(parsed.price, 1, MAX_CREDITS)) {
        return JSON.stringify(fail('invalid_price', 'price must be an integer in [1, ' + MAX_CREDITS + ']'));
    }

    var existing = readListing(nk, ctx.userId, parsed.listingId);
    if (existing) {
        return JSON.stringify({
            ok: true,
            applied: false,
            duplicate: true,
            status: existing.value.status,
            listingId: parsed.listingId
        });
    }

    var rec = readCharacter(nk, ctx.userId, parsed.characterId);
    if (!rec) {
        return JSON.stringify(fail('character_not_found', 'character must exist and belong to this account'));
    }
    var value = rec.value || {};
    if (!value.inventory) value.inventory = [];
    var stack = [{ id: parsed.itemId, count: parsed.count }];
    if (!hasStacks(value.inventory, stack)) {
        return JSON.stringify(fail('insufficient_items',
            'the character does not hold ' + parsed.count + ' x ' + parsed.itemId));
    }

    // Escrow: the listed stack leaves the seller's pack now and is held by the listing record.
    removeStacks(value.inventory, stack);
    var now = Math.floor(Date.now() / 1000);
    value.economyRevision = nextEconomyRevision(value);
    value.updatedAt = now;

    var listing = {
        listingId: parsed.listingId,
        sellerUserId: ctx.userId,
        sellerCharacterId: parsed.characterId,
        itemId: parsed.itemId,
        count: parsed.count,
        price: parsed.price,
        status: 'open',
        createdAt: now
    };

    try {
        nk.storageWrite([
            {
                collection: COLLECTION, key: parsed.characterId, userId: ctx.userId,
                value: value, version: rec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: MARKET_COLLECTION, key: parsed.listingId, userId: ctx.userId,
                value: listing, version: '*', permissionRead: 2, permissionWrite: 0
            }
        ]);
    } catch (e) {
        logger.warn('lf_market_list failed for %s: %s', parsed.listingId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }

    audit(logger, nk, ctx.userId, parsed.characterId, -1,
        'market_list:' + parsed.itemId + 'x' + parsed.count + '@' + parsed.price);
    return JSON.stringify({
        ok: true,
        applied: true,
        status: 'open',
        listingId: parsed.listingId,
        itemId: parsed.itemId,
        count: parsed.count,
        price: parsed.price
    });
};

/**
 * lf_market_browse
 * Body: { itemId?, limit? }   (both optional)
 * Reads at most MARKET_SCAN_LIMIT listing records across all accounts, keeps the open ones,
 * optional item filter, sorts cheapest first and returns up to `limit` (max 50).
 */
var marketBrowse = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_market_browse')) {
        return rateLimitedResponse();
    }
    var parsed = {};
    if (payload !== undefined && payload !== null && payload !== '') {
        try {
            parsed = JSON.parse(payload);
        } catch (e) {
            return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
        }
    }
    if (!parsed || typeof parsed !== 'object') {
        return JSON.stringify(fail('invalid_payload', 'payload must be a JSON object'));
    }
    var filterItem = parsed.itemId === undefined || parsed.itemId === null ? null : parsed.itemId;
    if (filterItem !== null && !isSafeId(filterItem)) {
        return JSON.stringify(fail('invalid_item_id', 'itemId must match [A-Za-z0-9_-]{1,40}'));
    }
    var limit = parsed.limit === undefined ? 20 : parsed.limit;
    if (!isIntegerInRange(limit, 1, MAX_MARKET_BROWSE)) {
        return JSON.stringify(fail('invalid_limit', 'limit must be an integer in [1, ' + MAX_MARKET_BROWSE + ']'));
    }

    var records;
    try {
        records = storageListToArray(nk.storageList(null, MARKET_COLLECTION, MARKET_SCAN_LIMIT));
    } catch (e) {
        logger.warn('lf_market_browse failed: %s', e);
        return JSON.stringify(fail('market_unavailable', 'could not read market listings'));
    }

    var open = [];
    for (var i = 0; i < records.length; i++) {
        var v = records[i].value || {};
        if (v.status !== 'open') continue;
        if (filterItem !== null && v.itemId !== filterItem) continue;
        open.push(publicListing(v, records[i].userId));
    }
    open.sort(function (a, b) {
        if (a.price !== b.price) return a.price - b.price;
        if (a.createdAt !== b.createdAt) return a.createdAt - b.createdAt;
        return a.listingId < b.listingId ? -1 : (a.listingId > b.listingId ? 1 : 0);
    });
    var page = open.slice(0, limit);
    return JSON.stringify({ ok: true, total: open.length, count: page.length, listings: page });
};

/**
 * lf_market_buy
 * Body: { listingId, sellerUserId, buyerCharacterId }
 * One atomic batch: buyer debited, buyer receives the escrowed stack, seller credited, listing sold.
 */
var marketBuy = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_market_buy')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object' ||
        !isSafeId(parsed.listingId) || !isValidUserId(parsed.sellerUserId) || !isSafeId(parsed.buyerCharacterId)) {
        return JSON.stringify(fail('invalid_payload', 'listingId, sellerUserId and buyerCharacterId are required'));
    }
    if (parsed.sellerUserId === ctx.userId) {
        return JSON.stringify(fail('same_account', 'you cannot buy your own listing'));
    }

    var listingRec = readListing(nk, parsed.sellerUserId, parsed.listingId);
    if (!listingRec) {
        return JSON.stringify(fail('listing_not_found', 'no such listing'));
    }
    var listing = listingRec.value;
    if (listing.status !== 'open') {
        return JSON.stringify(fail('listing_not_open', 'listing is already ' + listing.status));
    }

    var sellerRec = readCharacter(nk, listing.sellerUserId, listing.sellerCharacterId);
    var buyerRec = readCharacter(nk, ctx.userId, parsed.buyerCharacterId);
    if (!sellerRec || !buyerRec) {
        return JSON.stringify(fail('character_not_found', 'both characters must still exist'));
    }

    var sellerValue = sellerRec.value || {};
    var buyerValue = buyerRec.value || {};
    var buyerBalance = typeof buyerValue.credits === 'number' ? buyerValue.credits : 0;
    if (buyerBalance < listing.price) {
        return JSON.stringify(fail('insufficient_credits',
            'balance ' + buyerBalance + ' is below the price ' + listing.price));
    }
    if (!buyerValue.inventory) buyerValue.inventory = [];
    var stack = [{ id: listing.itemId, count: listing.count }];
    if (!canAddStacks(buyerValue.inventory, stack)) {
        return JSON.stringify(fail('inventory_full', 'your character cannot hold the listed items'));
    }

    var now = Math.floor(Date.now() / 1000);
    buyerValue.credits = buyerBalance - listing.price;
    addStacks(buyerValue.inventory, stack);
    buyerValue.economyRevision = nextEconomyRevision(buyerValue);
    buyerValue.updatedAt = now;

    sellerValue.credits = (typeof sellerValue.credits === 'number' ? sellerValue.credits : 0) + listing.price;
    sellerValue.economyRevision = nextEconomyRevision(sellerValue);
    sellerValue.updatedAt = now;

    listing.status = 'sold';
    listing.buyerUserId = ctx.userId;
    listing.buyerCharacterId = parsed.buyerCharacterId;
    listing.closedAt = now;

    try {
        nk.storageWrite([
            {
                collection: COLLECTION, key: parsed.buyerCharacterId, userId: ctx.userId,
                value: buyerValue, version: buyerRec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: COLLECTION, key: listing.sellerCharacterId, userId: listing.sellerUserId,
                value: sellerValue, version: sellerRec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: MARKET_COLLECTION, key: parsed.listingId, userId: listing.sellerUserId,
                value: listing, version: listingRec.version, permissionRead: 2, permissionWrite: 0
            }
        ]);
    } catch (e) {
        logger.warn('lf_market_buy failed for %s: %s', parsed.listingId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }

    audit(logger, nk, ctx.userId, parsed.buyerCharacterId, -1, 'market_buy:' + parsed.listingId + ':' + listing.price);
    audit(logger, nk, listing.sellerUserId, listing.sellerCharacterId, -1, 'market_sold:' + parsed.listingId + ':' + listing.price);
    return JSON.stringify({
        ok: true,
        applied: true,
        status: 'sold',
        listingId: parsed.listingId,
        itemId: listing.itemId,
        count: listing.count,
        price: listing.price,
        buyerBalance: buyerValue.credits
    });
};

/**
 * lf_market_cancel
 * Body: { listingId, sellerUserId }
 * Only the seller account may withdraw an open listing; the escrowed stack returns to the
 * seller character that listed it.
 */
var marketCancel = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_market_cancel')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object' || !isSafeId(parsed.listingId) || !isValidUserId(parsed.sellerUserId)) {
        return JSON.stringify(fail('invalid_payload', 'listingId and sellerUserId are required'));
    }

    var rec = readListing(nk, parsed.sellerUserId, parsed.listingId);
    if (!rec) {
        return JSON.stringify(fail('listing_not_found', 'no such listing'));
    }
    var listing = rec.value;
    if (listing.sellerUserId !== ctx.userId || parsed.sellerUserId !== ctx.userId) {
        return JSON.stringify(fail('not_seller', 'only the seller may cancel a listing'));
    }
    if (listing.status !== 'open') {
        return JSON.stringify(fail('listing_not_open', 'listing is already ' + listing.status));
    }

    var sellerRec = readCharacter(nk, listing.sellerUserId, listing.sellerCharacterId);
    if (!sellerRec) {
        return JSON.stringify(fail('character_not_found', 'the seller character no longer exists'));
    }
    var sellerValue = sellerRec.value || {};
    if (!sellerValue.inventory) sellerValue.inventory = [];
    var stack = [{ id: listing.itemId, count: listing.count }];
    if (!canAddStacks(sellerValue.inventory, stack)) {
        return JSON.stringify(fail('inventory_full', 'the seller cannot hold the refunded items'));
    }
    addStacks(sellerValue.inventory, stack);
    var now = Math.floor(Date.now() / 1000);
    sellerValue.economyRevision = nextEconomyRevision(sellerValue);
    sellerValue.updatedAt = now;
    listing.status = 'cancelled';
    listing.closedAt = now;

    try {
        nk.storageWrite([
            {
                collection: COLLECTION, key: listing.sellerCharacterId, userId: listing.sellerUserId,
                value: sellerValue, version: sellerRec.version, permissionRead: 1, permissionWrite: 0
            },
            {
                collection: MARKET_COLLECTION, key: parsed.listingId, userId: parsed.sellerUserId,
                value: listing, version: rec.version, permissionRead: 2, permissionWrite: 0
            }
        ]);
    } catch (e) {
        logger.warn('lf_market_cancel failed for %s: %s', parsed.listingId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }

    audit(logger, nk, listing.sellerUserId, listing.sellerCharacterId, -1, 'market_cancel:' + parsed.listingId);
    return JSON.stringify({
        ok: true,
        applied: true,
        status: 'cancelled',
        listingId: parsed.listingId,
        refunded: listing.count
    });
};

/**
 * lf_market_my_listings
 * Body: {} (ignored)
 * Returns the caller's own listings (open, sold and cancelled), newest first, up to 50.
 */
var marketMyListings = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_market_my_listings')) {
        return rateLimitedResponse();
    }
    var records;
    try {
        records = storageListToArray(nk.storageList(ctx.userId, MARKET_COLLECTION, MARKET_SCAN_LIMIT));
    } catch (e) {
        logger.warn('lf_market_my_listings failed: %s', e);
        return JSON.stringify(fail('market_unavailable', 'could not read listings'));
    }
    var out = [];
    for (var i = 0; i < records.length; i++) {
        var v = records[i].value || {};
        if (!v.listingId) continue;
        var l = publicListing(v, records[i].userId);
        l.closedAt = v.closedAt || 0;
        l.buyerUserId = v.buyerUserId || null;
        out.push(l);
    }
    out.sort(function (a, b) {
        if (a.createdAt !== b.createdAt) return b.createdAt - a.createdAt;
        return a.listingId < b.listingId ? -1 : (a.listingId > b.listingId ? 1 : 0);
    });
    return JSON.stringify({ ok: true, count: Math.min(out.length, MAX_MARKET_BROWSE), listings: out.slice(0, MAX_MARKET_BROWSE) });
};

// ---------------------------------------------------------------------------------------------
// Frontier Guilds: persisted player organizations (backend, 2026-12-30)
//
//   lf_guild_create  { guildId, name, tag, characterId }   founder creates a guild (idempotency key)
//   lf_guild_info    { guildId }                            public guild sheet (members, leader)
//   lf_guild_list    {}                                     up to 50 guild summaries
//   lf_guild_my      {}                                     the caller's guild (pointer lookup)
//   lf_guild_join    { guildId, characterId }               join an open guild (cap 16 members)
//   lf_guild_leave   { guildId }                            leave; leader auto-promotes the next member;
//                                                           the last member leaving disbands the guild
//   lf_guild_kick    { guildId, targetUserId }              leader removes a member
//
// Storage model:
//   lf_guild        one shared record per guild (SYSTEM_USER_ID, key = guildId, public read)
//   lf_guild_member one pointer per account (userId, key 'guild' -> { guildId, joinedAt })
// The guild record is the single source of truth and is always written compare-and-swap (version),
// so concurrent joins/kicks cannot lose a member. The pointer record is a lookup index; pointer
// writes/deletes happen after the guild write and are self-healing: a pointer whose guild is gone
// or no longer lists the caller is treated as "not in a guild" and cleared on the next read/join.
// ---------------------------------------------------------------------------------------------

var GUILD_COLLECTION = 'lf_guild';
var GUILD_MEMBER_COLLECTION = 'lf_guild_member';
var GUILD_MEMBER_KEY = 'guild';
var MAX_GUILD_MEMBERS = 16;
var MAX_GUILD_NAME = 32;
var MAX_GUILD_LIST = 50;
var GUILD_TAG_PATTERN = /^[A-Z0-9]{2,5}$/;

function normalizeGuildText(raw, maxLength) {
    if (typeof raw !== 'string') {
        return null;
    }
    // strip control characters, collapse whitespace, trim
    var cleaned = raw.replace(/[\u0000-\u001f\u007f]/g, ' ').replace(/\s+/g, ' ').trim();
    if (cleaned.length < 1 || cleaned.length > maxLength) {
        return null;
    }
    return cleaned;
}

function readGuild(nk, guildId) {
    var records = nk.storageRead([{
        collection: GUILD_COLLECTION,
        key: guildId,
        userId: SYSTEM_USER_ID
    }]);
    return records.length > 0 ? records[0] : null;
}

function readGuildPointer(nk, userId) {
    var records = nk.storageRead([{
        collection: GUILD_MEMBER_COLLECTION,
        key: GUILD_MEMBER_KEY,
        userId: userId
    }]);
    return records.length > 0 ? records[0] : null;
}

function publicGuild(v) {
    var members = [];
    var list = v.members || [];
    for (var i = 0; i < list.length; i++) {
        members.push({
            userId: list[i].userId,
            name: list[i].name,
            role: list[i].role,
            characterId: list[i].characterId,
            joinedAt: list[i].joinedAt || 0
        });
    }
    return {
        guildId: v.guildId,
        name: v.name,
        tag: v.tag,
        leaderName: v.leaderName || '',
        memberCount: members.length,
        maxMembers: MAX_GUILD_MEMBERS,
        createdAt: v.createdAt || 0,
        members: members
    };
}

function findGuildMember(guild, userId) {
    var list = guild.members || [];
    for (var i = 0; i < list.length; i++) {
        if (list[i].userId === userId) {
            return i;
        }
    }
    return -1;
}

var guildCreate = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_guild_create')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object') {
        return JSON.stringify(fail('invalid_payload', 'payload must be a JSON object'));
    }
    if (!isSafeId(parsed.guildId)) {
        return JSON.stringify(fail('invalid_guild_id', 'guildId must match [A-Za-z0-9_-]{1,40}'));
    }
    var name = normalizeGuildText(parsed.name, MAX_GUILD_NAME);
    if (name === null) {
        return JSON.stringify(fail('invalid_name', 'name must be 1-' + MAX_GUILD_NAME + ' printable characters'));
    }
    if (typeof parsed.tag !== 'string' || !GUILD_TAG_PATTERN.test(parsed.tag.trim().toUpperCase())) {
        return JSON.stringify(fail('invalid_tag', 'tag must be 2-5 letters or digits'));
    }
    var tag = parsed.tag.trim().toUpperCase();
    if (!isSafeId(parsed.characterId)) {
        return JSON.stringify(fail('invalid_character_id', 'characterId must match [A-Za-z0-9_-]{1,40}'));
    }

    var existing = readGuild(nk, parsed.guildId);
    if (existing) {
        if (existing.value.leaderUserId === ctx.userId) {
            return JSON.stringify({ ok: true, applied: false, duplicate: true, guildId: parsed.guildId, tag: existing.value.tag });
        }
        return JSON.stringify(fail('guild_exists', 'a different guild already uses this guildId'));
    }

    var pointer = readGuildPointer(nk, ctx.userId);
    if (pointer && pointer.value && pointer.value.guildId) {
        var current = readGuild(nk, pointer.value.guildId);
        if (current && findGuildMember(current.value, ctx.userId) >= 0) {
            return JSON.stringify(fail('already_in_guild', 'leave your current guild first'));
        }
        // stale pointer (guild gone or caller not a member): clear it and continue
        try {
            nk.storageDelete([{ collection: GUILD_MEMBER_COLLECTION, key: GUILD_MEMBER_KEY, userId: ctx.userId, version: pointer.version }]);
        } catch (e) { /* self-heals on the next read */ }
    }

    var character = readCharacter(nk, ctx.userId, parsed.characterId);
    if (!character) {
        return JSON.stringify(fail('character_not_found', 'character must exist and belong to this account'));
    }

    var all = storageListToArray(nk.storageList(null, GUILD_COLLECTION, 100));
    for (var i = 0; i < all.length; i++) {
        var v = all[i].value || {};
        if (v.tag === tag) {
            return JSON.stringify(fail('tag_taken', 'guild tag ' + tag + ' is already in use'));
        }
    }

    var now = Math.floor(Date.now() / 1000);
    var memberName = (character.value && character.value.name) ? character.value.name : 'Pilot';
    var guild = {
        guildId: parsed.guildId,
        name: name,
        tag: tag,
        leaderUserId: ctx.userId,
        leaderName: memberName,
        members: [{
            userId: ctx.userId,
            characterId: parsed.characterId,
            name: memberName,
            role: 'leader',
            joinedAt: now
        }],
        createdAt: now
    };

    try {
        nk.storageWrite([
            {
                collection: GUILD_MEMBER_COLLECTION, key: GUILD_MEMBER_KEY, userId: ctx.userId,
                value: { guildId: parsed.guildId, joinedAt: now }, version: '*', permissionRead: 1, permissionWrite: 0
            },
            {
                collection: GUILD_COLLECTION, key: parsed.guildId, userId: SYSTEM_USER_ID,
                value: guild, version: '*', permissionRead: 2, permissionWrite: 0
            }
        ]);
    } catch (e) {
        logger.warn('lf_guild_create failed for %s: %s', parsed.guildId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }

    audit(logger, nk, ctx.userId, parsed.characterId, -1, 'guild_create:' + parsed.guildId);
    return JSON.stringify({ ok: true, applied: true, guildId: parsed.guildId, name: name, tag: tag, memberCount: 1 });
};

var guildInfo = function (ctx, logger, nk, payload) {
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object' || !isSafeId(parsed.guildId)) {
        return JSON.stringify(fail('invalid_guild_id', 'guildId must match [A-Za-z0-9_-]{1,40}'));
    }
    var rec = readGuild(nk, parsed.guildId);
    if (!rec) {
        return JSON.stringify({ ok: true, found: false });
    }
    return JSON.stringify({ ok: true, found: true, guild: publicGuild(rec.value) });
};

var guildList = function (ctx, logger, nk, payload) {
    var all = storageListToArray(nk.storageList(null, GUILD_COLLECTION, 100));
    var out = [];
    for (var i = 0; i < all.length; i++) {
        var v = all[i].value || {};
        if (!v.guildId) continue;
        out.push({
            guildId: v.guildId,
            name: v.name,
            tag: v.tag,
            leaderName: v.leaderName || '',
            memberCount: (v.members || []).length,
            createdAt: v.createdAt || 0
        });
    }
    out.sort(function (a, b) {
        if (b.memberCount !== a.memberCount) return b.memberCount - a.memberCount;
        if (a.createdAt !== b.createdAt) return a.createdAt - b.createdAt;
        return a.guildId < b.guildId ? -1 : (a.guildId > b.guildId ? 1 : 0);
    });
    return JSON.stringify({ ok: true, total: out.length, count: Math.min(out.length, MAX_GUILD_LIST), guilds: out.slice(0, MAX_GUILD_LIST) });
};

var guildMy = function (ctx, logger, nk, payload) {
    var pointer = readGuildPointer(nk, ctx.userId);
    if (!pointer || !pointer.value || !pointer.value.guildId) {
        return JSON.stringify({ ok: true, inGuild: false });
    }
    var rec = readGuild(nk, pointer.value.guildId);
    if (!rec || findGuildMember(rec.value, ctx.userId) < 0) {
        // stale pointer: best-effort cleanup
        try {
            nk.storageDelete([{ collection: GUILD_MEMBER_COLLECTION, key: GUILD_MEMBER_KEY, userId: ctx.userId, version: pointer.version }]);
        } catch (e) { /* ignore */ }
        return JSON.stringify({ ok: true, inGuild: false });
    }
    return JSON.stringify({ ok: true, inGuild: true, guild: publicGuild(rec.value) });
};

var guildJoin = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_guild_join')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object' || !isSafeId(parsed.guildId) || !isSafeId(parsed.characterId)) {
        return JSON.stringify(fail('invalid_payload', 'guildId and characterId must match [A-Za-z0-9_-]{1,40}'));
    }

    var pointer = readGuildPointer(nk, ctx.userId);
    if (pointer && pointer.value && pointer.value.guildId) {
        var current = readGuild(nk, pointer.value.guildId);
        if (current && findGuildMember(current.value, ctx.userId) >= 0) {
            if (pointer.value.guildId === parsed.guildId) {
                return JSON.stringify({ ok: true, applied: false, duplicate: true, guildId: parsed.guildId });
            }
            return JSON.stringify(fail('already_in_guild', 'leave your current guild first'));
        }
        // stale pointer: clear and continue
        try {
            nk.storageDelete([{ collection: GUILD_MEMBER_COLLECTION, key: GUILD_MEMBER_KEY, userId: ctx.userId, version: pointer.version }]);
            pointer = null;
        } catch (e) { pointer = null; }
    }

    var rec = readGuild(nk, parsed.guildId);
    if (!rec) {
        return JSON.stringify(fail('guild_not_found', 'no such guild'));
    }
    var guild = rec.value;
    if (!guild.members) guild.members = [];
    if (findGuildMember(guild, ctx.userId) >= 0) {
        return JSON.stringify(fail('already_member', 'already a member of this guild'));
    }
    if (guild.members.length >= MAX_GUILD_MEMBERS) {
        return JSON.stringify(fail('guild_full', 'guild has reached ' + MAX_GUILD_MEMBERS + ' members'));
    }
    var character = readCharacter(nk, ctx.userId, parsed.characterId);
    if (!character) {
        return JSON.stringify(fail('character_not_found', 'character must exist and belong to this account'));
    }
    var now = Math.floor(Date.now() / 1000);
    guild.members.push({
        userId: ctx.userId,
        characterId: parsed.characterId,
        name: (character.value && character.value.name) ? character.value.name : 'Pilot',
        role: 'member',
        joinedAt: now
    });

    try {
        nk.storageWrite([
            {
                collection: GUILD_COLLECTION, key: parsed.guildId, userId: SYSTEM_USER_ID,
                value: guild, version: rec.version, permissionRead: 2, permissionWrite: 0
            },
            {
                collection: GUILD_MEMBER_COLLECTION, key: GUILD_MEMBER_KEY, userId: ctx.userId,
                value: { guildId: parsed.guildId, joinedAt: now }, version: '*', permissionRead: 1, permissionWrite: 0
            }
        ]);
    } catch (e) {
        logger.warn('lf_guild_join failed for %s: %s', parsed.guildId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }
    audit(logger, nk, ctx.userId, parsed.characterId, -1, 'guild_join:' + parsed.guildId);
    return JSON.stringify({ ok: true, applied: true, guildId: parsed.guildId, memberCount: guild.members.length });
};

var guildLeave = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_guild_leave')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object' || !isSafeId(parsed.guildId)) {
        return JSON.stringify(fail('invalid_guild_id', 'guildId must match [A-Za-z0-9_-]{1,40}'));
    }

    var pointer = readGuildPointer(nk, ctx.userId);
    if (!pointer || !pointer.value || pointer.value.guildId !== parsed.guildId) {
        return JSON.stringify(fail('not_in_guild', 'you are not a member of that guild'));
    }
    var rec = readGuild(nk, parsed.guildId);
    if (!rec) {
        // guild vanished: clear the pointer
        try {
            nk.storageDelete([{ collection: GUILD_MEMBER_COLLECTION, key: GUILD_MEMBER_KEY, userId: ctx.userId, version: pointer.version }]);
        } catch (e) { /* ignore */ }
        return JSON.stringify({ ok: true, left: true, disbanded: true });
    }
    var guild = rec.value;
    if (!guild.members) guild.members = [];
    var idx = findGuildMember(guild, ctx.userId);
    if (idx < 0) {
        try {
            nk.storageDelete([{ collection: GUILD_MEMBER_COLLECTION, key: GUILD_MEMBER_KEY, userId: ctx.userId, version: pointer.version }]);
        } catch (e) { /* ignore */ }
        return JSON.stringify(fail('not_in_guild', 'you are not a member of that guild'));
    }
    var wasLeader = guild.members[idx].role === 'leader';
    guild.members.splice(idx, 1);
    var disbanded = guild.members.length === 0;
    var newLeaderName = '';
    if (!disbanded && wasLeader) {
        guild.members[0].role = 'leader';
        guild.leaderUserId = guild.members[0].userId;
        guild.leaderName = guild.members[0].name;
        newLeaderName = guild.members[0].name;
    }

    try {
        if (disbanded) {
            nk.storageDelete([{ collection: GUILD_COLLECTION, key: parsed.guildId, userId: SYSTEM_USER_ID, version: rec.version }]);
        } else {
            nk.storageWrite([{
                collection: GUILD_COLLECTION, key: parsed.guildId, userId: SYSTEM_USER_ID,
                value: guild, version: rec.version, permissionRead: 2, permissionWrite: 0
            }]);
        }
    } catch (e) {
        logger.warn('lf_guild_leave failed for %s: %s', parsed.guildId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }
    // The guild write above is authoritative; a failed pointer delete self-heals on the next read.
    try {
        nk.storageDelete([{ collection: GUILD_MEMBER_COLLECTION, key: GUILD_MEMBER_KEY, userId: ctx.userId, version: pointer.version }]);
    } catch (e) { /* self-heals via lf_guild_my / lf_guild_join */ }

    audit(logger, nk, ctx.userId, guild.leaderUserId || 'guild', -1, 'guild_leave:' + parsed.guildId);
    return JSON.stringify({
        ok: true,
        left: true,
        disbanded: disbanded,
        guildId: parsed.guildId,
        memberCount: guild.members.length,
        newLeaderName: newLeaderName
    });
};

var guildKick = function (ctx, logger, nk, payload) {
    if (economyRateLimited(ctx, logger, nk, 'lf_guild_kick')) {
        return rateLimitedResponse();
    }
    var parsed;
    try {
        parsed = JSON.parse(payload);
    } catch (e) {
        return JSON.stringify(fail('invalid_json', 'payload is not valid JSON'));
    }
    if (!parsed || typeof parsed !== 'object' || !isSafeId(parsed.guildId) || !isValidUserId(parsed.targetUserId)) {
        return JSON.stringify(fail('invalid_payload', 'guildId and targetUserId are required'));
    }
    if (parsed.targetUserId === ctx.userId) {
        return JSON.stringify(fail('cannot_kick_self', 'use lf_guild_leave to leave the guild'));
    }

    var rec = readGuild(nk, parsed.guildId);
    if (!rec) {
        return JSON.stringify(fail('guild_not_found', 'no such guild'));
    }
    var guild = rec.value;
    if (!guild.members) guild.members = [];
    var callerIdx = findGuildMember(guild, ctx.userId);
    if (callerIdx < 0) {
        return JSON.stringify(fail('not_in_guild', 'you are not a member of that guild'));
    }
    if (guild.members[callerIdx].role !== 'leader') {
        return JSON.stringify(fail('not_leader', 'only the guild leader may kick a member'));
    }
    var targetIdx = findGuildMember(guild, parsed.targetUserId);
    if (targetIdx < 0) {
        return JSON.stringify(fail('member_not_found', 'that account is not a member of this guild'));
    }
    guild.members.splice(targetIdx, 1);

    try {
        nk.storageWrite([{
            collection: GUILD_COLLECTION, key: parsed.guildId, userId: SYSTEM_USER_ID,
            value: guild, version: rec.version, permissionRead: 2, permissionWrite: 0
        }]);
    } catch (e) {
        logger.warn('lf_guild_kick failed for %s: %s', parsed.guildId, e);
        return JSON.stringify(fail('conflict', 'concurrent write detected; reload and retry'));
    }
    // Remove the kicked account's pointer (best effort; self-heals if this fails).
    try {
        var targetPointer = readGuildPointer(nk, parsed.targetUserId);
        if (targetPointer && targetPointer.value && targetPointer.value.guildId === parsed.guildId) {
            nk.storageDelete([{
                collection: GUILD_MEMBER_COLLECTION, key: GUILD_MEMBER_KEY,
                userId: parsed.targetUserId, version: targetPointer.version
            }]);
        }
    } catch (e) { /* self-heals */ }

    audit(logger, nk, ctx.userId, guild.leaderUserId || 'guild', -1, 'guild_kick:' + parsed.guildId);
    return JSON.stringify({ ok: true, kicked: true, guildId: parsed.guildId, memberCount: guild.members.length });
};

function InitModule(ctx, logger, nk, initializer) {
    initializer.registerRpc('lf_health', health);
    initializer.registerRpc('lf_save_character', saveCharacter);
    initializer.registerRpc('lf_load_character', loadCharacter);
    initializer.registerRpc('lf_list_characters', listCharacters);
    initializer.registerRpc('lf_create_character', createCharacter);
    initializer.registerRpc('lf_transfer_credits', transferCredits);
    initializer.registerRpc('lf_trade_offer', tradeOffer);
    initializer.registerRpc('lf_trade_accept', tradeAccept);
    initializer.registerRpc('lf_trade_cancel', tradeCancel);
    initializer.registerRpc('lf_market_list', marketList);
    initializer.registerRpc('lf_market_browse', marketBrowse);
    initializer.registerRpc('lf_market_buy', marketBuy);
    initializer.registerRpc('lf_market_cancel', marketCancel);
    initializer.registerRpc('lf_market_my_listings', marketMyListings);
    initializer.registerRpc('lf_guild_create', guildCreate);
    initializer.registerRpc('lf_guild_info', guildInfo);
    initializer.registerRpc('lf_guild_list', guildList);
    initializer.registerRpc('lf_guild_my', guildMy);
    initializer.registerRpc('lf_guild_join', guildJoin);
    initializer.registerRpc('lf_guild_leave', guildLeave);
    initializer.registerRpc('lf_guild_kick', guildKick);
    initializer.registerRpc('lf_save_world', saveWorld);
    initializer.registerRpc('lf_load_world', loadWorld);
    initializer.registerRpc('lf_chat_load', chatLoad);
    initializer.registerRpc('lf_chat_append', chatAppend);
    initializer.registerRpc('lf_chat_delete', chatDelete);
    logger.info('THE LIVING FRONTIER persistence module loaded (v9: + guild member userId for kick).');
}
