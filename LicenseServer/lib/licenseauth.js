const crypto = require('crypto');

const DEFAULT_CONFIG = {
  name: process.env.LICENSEAUTH_NAME || 'voptimizerpro',
  ownerid: process.env.LICENSEAUTH_OWNERID || 'ExW4O0Ru2T',
  secret: process.env.LICENSEAUTH_SECRET || '1ea8476eb64ddbd2c1de0cb550253ed290404540d115b69af1561fe0146a40c5',
  version: process.env.LICENSEAUTH_VERSION || '1.0',
  url: process.env.LICENSEAUTH_URL || 'https://licenseauth.help/api/1.3/'
};

// Matches Windows SID format from LicenseAuth C++ utils::get_hwid().
// Satisfies Force HWID while probing legacy user status without passing blank HWID.
const PROBE_HWID = 'S-1-5-21-0000000000-0000000000-0000000000-9999';

function verifyHmacSignature(key, rawBody, signatureHeader) {
  if (!signatureHeader || typeof signatureHeader !== 'string') {
    return false;
  }
  const received = signatureHeader.trim().toLowerCase().slice(0, 64);
  if (received.length !== 64) {
    return false;
  }
  const expected = crypto
    .createHmac('sha256', key)
    .update(rawBody, 'utf8')
    .digest('hex');

  return crypto.timingSafeEqual(
    Buffer.from(received, 'utf8'),
    Buffer.from(expected, 'utf8')
  );
}

async function postForm(url, params, timeoutMs = 12000) {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeoutMs);
  try {
    const res = await fetch(url, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/x-www-form-urlencoded',
        'User-Agent': 'V-Optimizer-UpgradeCheck/2.0'
      },
      body: new URLSearchParams(params).toString(),
      signal: controller.signal
    });
    const rawBody = await res.text();
    const signatureHeader = res.headers.get('signature') || '';
    return { status: res.status, rawBody, signatureHeader };
  } finally {
    clearTimeout(timer);
  }
}

function safeJsonParse(raw) {
  if (!raw || typeof raw !== 'string') return null;
  try {
    return JSON.parse(raw);
  } catch (e) {
    return null;
  }
}

function classifyLoginResponse(loginJson) {
  if (!loginJson || typeof loginJson !== 'object') {
    return {
      eligible: false,
      status: 'INVALID_RESPONSE',
      statusLabel: 'Invalid Response',
      message: 'Unreadable JSON response from LicenseAuth server.',
      rawMessage: ''
    };
  }

  const rawMsg = String(loginJson.message || '').trim();
  const lower = rawMsg.toLowerCase();

  if (loginJson.success === true) {
    const info = loginJson.info && typeof loginJson.info === 'object' ? loginJson.info : {};
    const subs = Array.isArray(info.subscriptions) ? info.subscriptions : [];
    if (subs.length > 0) {
      const nowSec = Math.floor(Date.now() / 1000);
      const hasActiveSub = subs.some(s => {
        const exp = Number(s && s.expiry);
        const left = Number(s && s.timeleft);
        return !Number.isFinite(exp) || exp === 0 || exp > nowSec || (Number.isFinite(left) && left > 0);
      });
      if (!hasActiveSub) {
        return {
          eligible: false,
          status: 'EXPIRED',
          statusLabel: 'Expired',
          message: 'LicenseAuth account subscription has expired.',
          rawMessage: rawMsg || 'Subscription expired',
          info
        };
      }
    }

    return {
      eligible: true,
      status: 'ACTIVE',
      statusLabel: 'Active',
      message: 'LicenseAuth account verified Active.',
      rawMessage: rawMsg || 'Logged in!',
      info
    };
  }

  // Explicitly reject invalid usernames, wrong passwords, bans, expirations, and session errors.
  if (/invalid\s*(username|user|pass|password|login|credential|ver|session|app)|username.*not|doesn'?t exist|does not exist|wrong pass|password.*(doesn'?t|does not|not).*match|password.*mismatch|user.*not found/i.test(lower)) {
    return {
      eligible: false,
      status: 'INVALID',
      statusLabel: 'Invalid',
      message: rawMsg || 'Invalid username or password on LicenseAuth.',
      rawMessage: rawMsg
    };
  }

  if (/ban|blacklist|suspend/i.test(lower)) {
    return {
      eligible: false,
      status: 'BANNED',
      statusLabel: 'Banned / Blacklisted',
      message: rawMsg || 'LicenseAuth account is banned or blacklisted.',
      rawMessage: rawMsg
    };
  }

  if (/expir|subscription is over|no subscription|no active|sub.*ended|paused|disabled|inactive/i.test(lower)) {
    return {
      eligible: false,
      status: 'EXPIRED',
      statusLabel: 'Expired / Inactive',
      message: rawMsg || 'LicenseAuth subscription is expired or inactive.',
      rawMessage: rawMsg
    };
  }

  if (/force hwid|session|application not found|invalidver|not initialized|tamper/i.test(lower)) {
    return {
      eligible: false,
      status: 'ERROR',
      statusLabel: 'Auth Error',
      message: rawMsg || 'LicenseAuth protocol error.',
      rawMessage: rawMsg
    };
  }

  // Existing V1 customers bound to their own PC trigger HWID mismatch on server probe.
  if (/hwid|hardware/i.test(lower)) {
    return {
      eligible: true,
      status: 'HWID_LOCKED',
      statusLabel: 'Active (HWID Lock)',
      message: `LicenseAuth status "${rawMsg}" verified as Active (HWID Locked).`,
      rawMessage: rawMsg
    };
  }

  return {
    eligible: false,
    status: 'REJECTED',
    statusLabel: 'Not Eligible',
    message: rawMsg || 'Account did not pass LicenseAuth verification.',
    rawMessage: rawMsg
  };
}

async function checkLicenseAuthUser(username, password, overrides = {}) {
  const cfg = { ...DEFAULT_CONFIG, ...overrides };
  const cleanUser = String(username || '').trim();
  const cleanPass = String(password || '').trim();

  if (!cleanUser || !cleanPass) {
    return {
      eligible: false,
      status: 'MISSING_CREDENTIALS',
      statusLabel: 'Missing Input',
      message: 'Username and password are required.',
      rawMessage: ''
    };
  }

  // Match x86/lib/auth.cpp init(): 16-char random sentKey + enckey = sentKey + "-" + secret
  const sentKey = crypto.randomBytes(8).toString('hex');
  const enckey = `${sentKey}-${cfg.secret}`;

  let initResp;
  try {
    initResp = await postForm(cfg.url, {
      type: 'init',
      ver: cfg.version,
      hash: '',
      enckey: sentKey,
      name: cfg.name,
      ownerid: cfg.ownerid
    });
  } catch (err) {
    return {
      eligible: false,
      status: 'NETWORK_ERROR',
      statusLabel: 'Connection Error',
      message: `Failed connecting to LicenseAuth API: ${err.message || err}`,
      rawMessage: ''
    };
  }

  if (initResp.rawBody === 'LicenseAuth_Invalid') {
    return {
      eligible: false,
      status: 'APP_NOT_FOUND',
      statusLabel: 'App Invalid',
      message: 'LicenseAuth application not found (check app name / ownerid).',
      rawMessage: initResp.rawBody
    };
  }

  if (!verifyHmacSignature(cfg.secret, initResp.rawBody, initResp.signatureHeader)) {
    return {
      eligible: false,
      status: 'SIG_FAILED',
      statusLabel: 'Signature Failed',
      message: 'LicenseAuth init HMAC signature check failed.',
      rawMessage: ''
    };
  }

  const initJson = safeJsonParse(initResp.rawBody);
  if (!initJson || !initJson.success || !initJson.sessionid) {
    return {
      eligible: false,
      status: 'INIT_FAILED',
      statusLabel: 'Init Failed',
      message: (initJson && initJson.message) || 'LicenseAuth session initialization failed.',
      rawMessage: (initJson && initJson.message) || ''
    };
  }

  let loginResp;
  try {
    loginResp = await postForm(cfg.url, {
      type: 'login',
      username: cleanUser,
      pass: cleanPass,
      hwid: PROBE_HWID,
      sessionid: initJson.sessionid,
      name: cfg.name,
      ownerid: cfg.ownerid
    });
  } catch (err) {
    return {
      eligible: false,
      status: 'NETWORK_ERROR',
      statusLabel: 'Connection Error',
      message: `LicenseAuth login check failed: ${err.message || err}`,
      rawMessage: ''
    };
  }

  if (!verifyHmacSignature(enckey, loginResp.rawBody, loginResp.signatureHeader)) {
    return {
      eligible: false,
      status: 'SIG_FAILED',
      statusLabel: 'Signature Failed',
      message: 'LicenseAuth login HMAC signature check failed.',
      rawMessage: ''
    };
  }

  const loginJson = safeJsonParse(loginResp.rawBody);
  return classifyLoginResponse(loginJson);
}

module.exports = {
  checkLicenseAuthUser,
  classifyLoginResponse,
  DEFAULT_CONFIG
};
