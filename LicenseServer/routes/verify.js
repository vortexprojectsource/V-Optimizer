const { verifyUser } = require('../lib/db');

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

  res.setHeader('Access-Control-Allow-Origin', '*');
  res.setHeader('Access-Control-Allow-Methods', 'GET, POST, OPTIONS');
  res.setHeader('Access-Control-Allow-Headers', 'Content-Type, Authorization');

  if (req.method === 'OPTIONS') {
    return res.status(200).end();
  }

  if (req.method !== 'POST') {
    return res.status(405).json({
      success: false,
      message: 'Method not allowed. Use POST with username, password, and hwid.'
    });
  }

  try {
    let body = {};
    try {
      body = req.body;
    } catch (parseErr) {
      return res.status(400).json({
        success: false,
        reason: 'INVALID_JSON',
        message: 'Invalid JSON request body.'
      });
    }
    if (Buffer.isBuffer(body)) {
      try { body = JSON.parse(body.toString('utf8')); } catch (e) { body = {}; }
    } else if (typeof body === 'string') {
      try { body = JSON.parse(body); } catch (e) { body = {}; }
    }
    body = body || {};

    const { username, password, hwid } = body;

    if (!username || !password) {
      return res.status(400).json({
        success: false,
        reason: 'MISSING_CREDENTIALS',
        message: 'Username and password are required.'
      });
    }

    const result = await verifyUser(username, password, hwid || 'UNKNOWN_HWID');

    if (result.success) {
      return res.status(200).json(result);
    } else {
      return res.status(403).json(result);
    }
  } catch (error) {
    console.error('Verify endpoint error:', error);
    return res.status(500).json({
      success: false,
      reason: 'SERVER_ERROR',
      message: 'Internal server verification error.'
    });
  }
};
