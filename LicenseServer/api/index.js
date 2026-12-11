const adminHandler = require('../routes/admin');
const verifyHandler = require('../routes/verify');

module.exports = async (req, res) => {
  const url = (req.url || '').split('?')[0];
  if (url.startsWith('/api/verify')) {
    return verifyHandler(req, res);
  }
  if (url.startsWith('/api/admin')) {
    return adminHandler(req, res);
  }
  res.statusCode = 404;
  res.setHeader('Content-Type', 'application/json');
  res.end(JSON.stringify({ success: false, message: 'Endpoint not found.' }));
};
