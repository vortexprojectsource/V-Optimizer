const fs = require('fs');
const path = require('path');

const PRICE_PER_USER = 70000; // Rp 70.000 per regular new user
const UPGRADE_PRICE = 30000;  // Rp 30.000 per LicenseAuth upgrade user
const REDIS_KEY = 'vortex_optimizer_v2_db';

function getRedisConfig() {
  const directPairs = [
    ['KV_REST_API_URL', 'KV_REST_API_TOKEN'],
    ['UPSTASH_REDIS_REST_URL', 'UPSTASH_REDIS_REST_TOKEN'],
    ['UPSTASH_KV_REST_API_URL', 'UPSTASH_KV_REST_API_TOKEN'],
    ['REDIS_REST_API_URL', 'REDIS_REST_API_TOKEN']
  ];
  for (const [uKey, tKey] of directPairs) {
    if (process.env[uKey] && process.env[tKey]) {
      return { url: String(process.env[uKey]).replace(/\/+$/, ''), token: String(process.env[tKey]), source: uKey };
    }
  }
  for (const key of Object.keys(process.env)) {
    if (key.endsWith('_REST_API_URL') && process.env[key]) {
      const prefix = key.slice(0, -'_REST_API_URL'.length);
      const token = process.env[`${prefix}_REST_API_TOKEN`];
      if (token) {
        return { url: String(process.env[key]).replace(/\/+$/, ''), token: String(token), source: key };
      }
    }
    if (key.endsWith('_REDIS_REST_URL') && process.env[key]) {
      const prefix = key.slice(0, -'_REDIS_REST_URL'.length);
      const token = process.env[`${prefix}_REDIS_REST_TOKEN`];
      if (token) {
        return { url: String(process.env[key]).replace(/\/+$/, ''), token: String(token), source: key };
      }
    }
  }
  return null;
}

let lastRedisError = null;

function getDbFilePath() {
  if (process.env.VERCEL || process.env.AWS_LAMBDA_FUNCTION_NAME) {
    return path.join('/tmp', 'vortex_db.json');
  }
  return path.join(__dirname, '..', 'db.json');
}

function getDefaultData() {
  return {
    isPaused: false,
    adminUser: process.env.ADMIN_USER || 'admin',
    adminPass: process.env.ADMIN_PASS || 'vortex2026',
    adminKey: process.env.ADMIN_KEY || 'vortex_admin_2026',
    users: [
      {
        id: 'usr_default_admin',
        username: 'calvi',
        password: 'password123',
        hwid: '',
        status: 'active',
        createdAt: new Date().toISOString(),
        lastLoginAt: null
      }
    ],
    bannedHwids: []
  };
}

let memoryDb = null;

async function redisCommand(commandArgs) {
  const cfg = getRedisConfig();
  if (!cfg) return null;

  const res = await fetch(cfg.url, {
    method: 'POST',
    headers: {
      Authorization: `Bearer ${cfg.token}`,
      'Content-Type': 'application/json'
    },
    body: JSON.stringify(commandArgs)
  });

  if (!res.ok) {
    const errText = await res.text().catch(() => '');
    throw new Error(`Redis REST error ${res.status}: ${errText}`);
  }
  return res.json();
}

function normalizeDb(data) {
  const def = getDefaultData();
  const db = (data && typeof data === 'object') ? data : def;
  if (!Array.isArray(db.users)) db.users = def.users;
  if (!Array.isArray(db.bannedHwids)) db.bannedHwids = [];
  if (typeof db.isPaused !== 'boolean') db.isPaused = false;
  db.adminUser = process.env.ADMIN_USER || db.adminUser || 'admin';
  db.adminPass = process.env.ADMIN_PASS || db.adminPass || 'vortex2026';
  db.adminKey = process.env.ADMIN_KEY || db.adminKey || 'vortex_admin_2026';
  return db;
}

async function loadDb() {
  const redis = getRedisConfig();
  if (redis) {
    try {
      const resp = await redisCommand(['GET', REDIS_KEY]);
      lastRedisError = null;
      if (resp && resp.result !== null && resp.result !== undefined && resp.result !== '') {
        const parsed = typeof resp.result === 'string' ? JSON.parse(resp.result) : resp.result;
        memoryDb = normalizeDb(parsed);
        return memoryDb;
      }
      // First boot with Redis (key absent): seed defaults once
      memoryDb = getDefaultData();
      await saveDb(memoryDb);
      return memoryDb;
    } catch (err) {
      lastRedisError = err && err.message ? err.message : String(err);
      console.error('Redis loadDb failed:', lastRedisError);
      // Do NOT fall through and overwrite Redis with default seed data on transient read errors
      if (memoryDb) return normalizeDb(memoryDb);
      throw err;
    }
  }

  if (memoryDb) return normalizeDb(memoryDb);

  const dbFile = getDbFilePath();
  try {
    if (fs.existsSync(dbFile)) {
      const raw = fs.readFileSync(dbFile, 'utf8');
      memoryDb = normalizeDb(JSON.parse(raw));
      return memoryDb;
    }
  } catch (err) {
    console.error('Error reading DB file, using defaults:', err);
  }

  memoryDb = getDefaultData();
  await saveDb(memoryDb);
  return memoryDb;
}

async function saveDb(data) {
  const clean = normalizeDb(data);
  memoryDb = clean;

  const redis = getRedisConfig();
  if (redis) {
    try {
      await redisCommand(['SET', REDIS_KEY, JSON.stringify(clean)]);
      lastRedisError = null;
    } catch (err) {
      lastRedisError = err && err.message ? err.message : String(err);
      console.error('Redis saveDb failed:', lastRedisError);
      throw err;
    }
  }

  const dbFile = getDbFilePath();
  try {
    fs.writeFileSync(dbFile, JSON.stringify(clean, null, 2), 'utf8');
  } catch (err) {
    if (!redis) console.error('Error writing DB file:', err);
  }
}

function getUserPrice(u) {
  if (u && typeof u.pricePaid === 'number' && Number.isFinite(u.pricePaid) && u.pricePaid >= 0) {
    return u.pricePaid;
  }
  if (u && (u.isUpgrade === true || u.source === 'upgrade')) {
    return UPGRADE_PRICE;
  }
  return PRICE_PER_USER;
}

async function getStats(existingDb = null) {
  const db = existingDb || await loadDb();
  const totalUsers = db.users.length;
  const activeUsers = db.users.filter(u => u.status === 'active').length;
  const bannedUsers = db.users.filter(u => u.status === 'banned').length;
  const bannedHwidsCount = db.bannedHwids.length;
  const upgradeUsersCount = db.users.filter(u => u.isUpgrade === true || u.source === 'upgrade' || getUserPrice(u) === UPGRADE_PRICE).length;
  const createUsersCount = totalUsers - upgradeUsersCount;
  const totalSalesIdr = db.users.reduce((sum, u) => sum + getUserPrice(u), 0);

  const redisCfg = getRedisConfig();
  const storageMode = redisCfg
    ? (lastRedisError ? 'redis-error' : 'redis-persistent')
    : ((process.env.VERCEL || process.env.AWS_LAMBDA_FUNCTION_NAME) ? 'ephemeral-tmp' : 'local-file');

  return {
    isPaused: db.isPaused,
    pricePerUser: PRICE_PER_USER,
    upgradePrice: UPGRADE_PRICE,
    totalUsers,
    createUsersCount,
    upgradeUsersCount,
    activeUsers,
    bannedUsers,
    bannedHwidsCount,
    totalSalesIdr,
    formattedRevenue: 'Rp ' + totalSalesIdr.toLocaleString('id-ID'),
    storageMode,
    storageDetail: redisCfg ? `Redis connected via ${redisCfg.source}` : (lastRedisError || 'No KV_REST_API_URL / UPSTASH_REDIS_REST_URL env loaded in this deployment')
  };
}

async function verifyUser(username, password, hwid) {
  const db = await loadDb();

  if (db.isPaused) {
    return {
      success: false,
      reason: 'SYSTEM_PAUSED',
      message: 'License server is temporarily paused for maintenance.'
    };
  }

  if (hwid && db.bannedHwids.some(b => b.hwid.toLowerCase() === hwid.toLowerCase())) {
    return {
      success: false,
      reason: 'HWID_BANNED',
      message: 'This hardware device (HWID) is permanently banned.'
    };
  }

  const user = db.users.find(u => u.username.toLowerCase() === (username || '').trim().toLowerCase());
  if (!user || user.password !== password) {
    return {
      success: false,
      reason: !user ? 'USER_NOT_FOUND' : 'INVALID_PASSWORD',
      message: 'Invalid username or password.'
    };
  }

  if (user.status === 'banned') {
    return {
      success: false,
      reason: 'USER_BANNED',
      message: 'Your license account has been suspended by administrator.'
    };
  }

  if (!user.hwid || user.hwid.trim() === '') {
    user.hwid = hwid;
    user.lastLoginAt = new Date().toISOString();
    await saveDb(db);
    return {
      success: true,
      username: user.username,
      hwid: user.hwid,
      message: 'First launch: Device HWID successfully bound to account.'
    };
  } else if (user.hwid.toLowerCase() !== (hwid || '').toLowerCase()) {
    return {
      success: false,
      reason: 'HWID_MISMATCH',
      message: 'HWID mismatch. This account is locked to a different device. Contact admin to reset.'
    };
  }

  user.lastLoginAt = new Date().toISOString();
  await saveDb(db);

  return {
    success: true,
    username: user.username,
    hwid: user.hwid,
    message: 'Authentication successful.'
  };
}

module.exports = {
  loadDb,
  saveDb,
  getStats,
  verifyUser,
  PRICE_PER_USER,
  UPGRADE_PRICE,
  getUserPrice
};
