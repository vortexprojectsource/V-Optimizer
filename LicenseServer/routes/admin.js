const { loadDb, saveDb, getStats, PRICE_PER_USER, UPGRADE_PRICE } = require('../lib/db');
const { checkLicenseAuthUser } = require('../lib/licenseauth');

module.exports = async (req, res) => {
  if (!res.status) {
    res.status = function(code) { this.statusCode = code; return this; };
  }
  if (!res.json) {
    res.json = function(data) {
      this.setHeader('Content-Type', 'application/json');
      this.end(JSON.stringify(data));
      return this;
    };
  }
  if (!res.send) {
    res.send = function(data) {
      this.end(data);
      return this;
    };
  }

  res.setHeader('Access-Control-Allow-Origin', '*');
  res.setHeader('Access-Control-Allow-Methods', 'GET, POST, OPTIONS');
  res.setHeader('Access-Control-Allow-Headers', 'Content-Type, Authorization, x-admin-key');

  if (req.method === 'OPTIONS') {
    return res.status(200).end();
  }

  const url = new URL(req.url, `http://${req.headers.host || 'localhost'}`);

  let body = req.body;
  if (Buffer.isBuffer(body)) {
    try { body = JSON.parse(body.toString('utf8')); } catch (e) { body = {}; }
  } else if (typeof body === 'string') {
    try { body = JSON.parse(body); } catch (e) { body = {}; }
  }
  body = body || {};

  const action = (req.query && req.query.action) || url.searchParams.get('action') || body.action || '';
  let db;
  try {
    db = await loadDb();
  } catch (dbErr) {
    return res.status(503).json({
      success: false,
      reason: 'STORAGE_UNAVAILABLE',
      message: 'Database temporarily unavailable. Retry in a moment.'
    });
  }

  if (action === 'login' || body.action === 'login') {
    const username = (body.username || '').trim();
    const password = (body.password || '').trim();
    const key = (body.key || '').trim();

    const adminUser = db.adminUser || 'admin';
    const adminPass = db.adminPass || 'vortex2026';
    const adminKey = db.adminKey || 'vortex_admin_2026';

    if ((username === adminUser && password === adminPass) || key === adminKey) {
      return res.status(200).json({
        success: true,
        token: adminKey,
        message: 'Admin authorization successful.'
      });
    }

    return res.status(401).json({
      success: false,
      message: 'Invalid administrative username or password.'
    });
  }

  const providedKey = req.headers['x-admin-key'] || body.adminKey || (req.query && req.query.adminKey) || url.searchParams.get('adminKey');
  const validKey = db.adminKey || 'vortex_admin_2026';
  if (!providedKey || providedKey !== validKey) {
    return res.status(401).json({
      success: false,
      reason: 'UNAUTHORIZED',
      message: 'Unauthorized: Admin authentication required.'
    });
  }

  try {
    if (req.method === 'GET' && (action === 'stats' || !action)) {
      return res.status(200).json({
        success: true,
        stats: await getStats(db),
        users: db.users,
        bannedHwids: db.bannedHwids
      });
    }

    if (action === 'create_user' || (req.method === 'POST' && body.action === 'create_user')) {
      const username = (body.username || '').trim();
      const password = (body.password || '').trim();
      const hwid = (body.hwid || '').trim();

      if (!username || !password) {
        return res.status(400).json({ success: false, message: 'Username and password are required.' });
      }

      const exists = db.users.some(u => u.username.toLowerCase() === username.toLowerCase());
      if (exists) {
        return res.status(400).json({ success: false, message: `Username "${username}" already exists.` });
      }

      const newUser = {
        id: 'usr_' + Date.now().toString(36) + Math.random().toString(36).slice(2, 7),
        username,
        password,
        hwid: hwid || '',
        status: 'active',
        source: 'create',
        isUpgrade: false,
        pricePaid: PRICE_PER_USER,
        createdAt: new Date().toISOString(),
        lastLoginAt: null
      };

      db.users.push(newUser);
      await saveDb(db);

      const stats = await getStats(db);
      return res.status(201).json({
        success: true,
        message: `User "${username}" created successfully! Revenue increased by Rp 70.000.`,
        user: newUser,
        stats
      });
    }

    if (
      action === 'upgrade_user' ||
      action === 'check_upgrade' ||
      (req.method === 'POST' && (body.action === 'upgrade_user' || body.action === 'check_upgrade'))
    ) {
      const username = (body.username || '').trim();
      const password = (body.password || '').trim();
      const isCheckOnly = (
        action === 'check_upgrade' ||
        body.action === 'check_upgrade' ||
        body.checkOnly === true
      );

      if (!username || !password) {
        return res.status(400).json({
          success: false,
          eligible: false,
          message: 'Username and password are required.'
        });
      }

      const alreadyInV2 = db.users.some(u => u.username.toLowerCase() === username.toLowerCase());
      if (alreadyInV2 && !isCheckOnly) {
        return res.status(409).json({
          success: false,
          eligible: false,
          alreadyInV2: true,
          licenseAuth: {
            eligible: false,
            status: 'ALREADY_EXISTS',
            statusLabel: 'Already in V2',
            message: `Username "${username}" already exists in V2 database.`
          },
          message: `Username "${username}" already exists in V2 database.`
        });
      }

      const laResult = await checkLicenseAuthUser(username, password);
      if (!laResult.eligible) {
        return res.status(403).json({
          success: false,
          eligible: false,
          alreadyInV2,
          licenseAuth: laResult,
          message: laResult.message || 'LicenseAuth account is invalid or inactive.'
        });
      }

      if (isCheckOnly) {
        return res.status(200).json({
          success: true,
          checkOnly: true,
          eligible: !alreadyInV2,
          alreadyInV2,
          licenseAuth: laResult,
          message: alreadyInV2
            ? `LicenseAuth status: ${laResult.statusLabel}, but "${username}" already exists in V2.`
            : `LicenseAuth status: ${laResult.statusLabel} — ready to upgrade (+Rp 30.000).`
        });
      }

      const upgradedUser = {
        id: 'usr_' + Date.now().toString(36) + Math.random().toString(36).slice(2, 7),
        username,
        password,
        hwid: '',
        status: 'active',
        source: 'upgrade',
        isUpgrade: true,
        pricePaid: UPGRADE_PRICE,
        licenseAuthStatus: laResult.status,
        licenseAuthStatusLabel: laResult.statusLabel,
        licenseAuthMessage: laResult.rawMessage || laResult.message,
        createdAt: new Date().toISOString(),
        lastLoginAt: null
      };

      db.users.push(upgradedUser);
      await saveDb(db);

      const stats = await getStats(db);
      return res.status(201).json({
        success: true,
        eligible: true,
        alreadyInV2: false,
        licenseAuth: laResult,
        message: `Upgrade approved! "${username}" (${laResult.statusLabel}) added to V2 (+Rp 30.000).`,
        user: upgradedUser,
        stats
      });
    }

    if (action === 'toggle_ban_user' || body.action === 'toggle_ban_user') {
      const username = (body.username || '').trim();
      const user = db.users.find(u => u.username.toLowerCase() === username.toLowerCase());
      if (!user) {
        return res.status(404).json({ success: false, message: `User "${username}" not found.` });
      }

      user.status = (user.status === 'banned') ? 'active' : 'banned';
      await saveDb(db);

      return res.status(200).json({
        success: true,
        message: `User "${username}" status changed to ${user.status.toUpperCase()}.`,
        user,
        stats: await getStats(db)
      });
    }

    if (action === 'reset_hwid' || body.action === 'reset_hwid') {
      const username = (body.username || '').trim();
      const user = db.users.find(u => u.username.toLowerCase() === username.toLowerCase());
      if (!user) {
        return res.status(404).json({ success: false, message: `User "${username}" not found.` });
      }

      const oldHwid = user.hwid;
      user.hwid = '';
      await saveDb(db);

      return res.status(200).json({
        success: true,
        message: `HWID lock cleared for user "${username}" (was: ${oldHwid || 'empty'}). Auto-binds on next PC launch.`,
        user
      });
    }

    if (action === 'delete_user' || body.action === 'delete_user') {
      const username = (body.username || '').trim();
      const initialLength = db.users.length;
      db.users = db.users.filter(u => u.username.toLowerCase() !== username.toLowerCase());

      if (db.users.length === initialLength) {
        return res.status(404).json({ success: false, message: `User "${username}" not found.` });
      }

      await saveDb(db);
      return res.status(200).json({
        success: true,
        message: `User "${username}" deleted permanently.`,
        stats: await getStats(db)
      });
    }

    if (action === 'ban_hwid' || body.action === 'ban_hwid') {
      const hwid = (body.hwid || '').trim();
      const reason = (body.reason || 'Hardware blacklist violation').trim();

      if (!hwid) {
        return res.status(400).json({ success: false, message: 'HWID is required.' });
      }

      const already = db.bannedHwids.some(b => b.hwid.toLowerCase() === hwid.toLowerCase());
      if (!already) {
        db.bannedHwids.push({
          hwid,
          reason,
          date: new Date().toISOString()
        });
        await saveDb(db);
      }

      return res.status(200).json({
        success: true,
        message: `HWID "${hwid}" has been permanently blacklisted.`,
        bannedHwids: db.bannedHwids
      });
    }

    if (action === 'unban_hwid' || body.action === 'unban_hwid') {
      const hwid = (body.hwid || '').trim();
      db.bannedHwids = db.bannedHwids.filter(b => b.hwid.toLowerCase() !== hwid.toLowerCase());
      await saveDb(db);

      return res.status(200).json({
        success: true,
        message: `HWID "${hwid}" unbanned successfully.`,
        bannedHwids: db.bannedHwids
      });
    }

    if (action === 'toggle_pause' || body.action === 'toggle_pause') {
      db.isPaused = !db.isPaused;
      await saveDb(db);

      return res.status(200).json({
        success: true,
        isPaused: db.isPaused,
        message: db.isPaused
          ? 'SYSTEM PAUSED: All user client logins are now temporarily blocked!'
          : 'SYSTEM RESUMED: User authentications are now active.'
      });
    }

    if (action === 'export') {
      res.setHeader('Content-Disposition', 'attachment; filename="vortex_license_backup.json"');
      res.setHeader('Content-Type', 'application/json');
      return res.status(200).send(JSON.stringify(db, null, 2));
    }

    if (action === 'import' && req.method === 'POST') {
      if (body.data && Array.isArray(body.data.users)) {
        await saveDb(body.data);
        return res.status(200).json({
          success: true,
          message: 'Database imported successfully.',
          stats: await getStats()
        });
      }
      return res.status(400).json({ success: false, message: 'Invalid database payload structure.' });
    }

    return res.status(404).json({ success: false, message: `Unknown admin action "${action}".` });
  } catch (error) {
    console.error('Admin API error:', error);
    return res.status(500).json({ success: false, message: 'Server error processing admin request.' });
  }
};
