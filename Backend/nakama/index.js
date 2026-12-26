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
var MAX_INVENTORY_ENTRIES = 64;
var MAX_STACK = 1000000;
var MAX_COORD = 200000.0; // world guard rail (cm)
var MAX_LEVEL = 200;
var MAX_XP = 100000000;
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

    return {
        ok: true,
        value: {
            characterId: raw.characterId,
            idempotencyKey: raw.idempotencyKey,
            seq: raw.seq,
            name: raw.name,
            level: raw.level,
            xp: raw.xp,
            hasScanner: raw.hasScanner,
            position: { x: raw.position.x, y: raw.position.y, z: raw.position.z },
            inventory: inventory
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
    }

    var record = {
        characterId: doc.characterId,
        idempotencyKey: doc.idempotencyKey,
        seq: doc.seq,
        name: doc.name,
        level: doc.level,
        xp: doc.xp,
        hasScanner: doc.hasScanner,
        position: doc.position,
        inventory: doc.inventory,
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

/** lf_health - liveness + module identity, used by the smoke tests and ops checks. */
var health = function (ctx, logger, nk, payload) {
    return JSON.stringify({
        ok: true,
        module: 'livingfrontier-persistence',
        version: 1,
        collection: COLLECTION
    });
};

function InitModule(ctx, logger, nk, initializer) {
    initializer.registerRpc('lf_health', health);
    initializer.registerRpc('lf_save_character', saveCharacter);
    initializer.registerRpc('lf_load_character', loadCharacter);
    logger.info('THE LIVING FRONTIER persistence module loaded (v1).');
}
