const http = require('http');
const fs = require('fs');
const path = require('path');
const verifyHandler = require('./routes/verify');
const adminHandler = require('./routes/admin');

const PORT = process.env.PORT || 3000;

const MIME_TYPES = {
  '.html': 'text/html',
  '.css': 'text/css',
  '.js': 'application/javascript',
  '.json': 'application/json',
  '.png': 'image/png',
  '.svg': 'image/svg+xml'
};

const server = http.createServer((req, res) => {
  let rawBody = '';
  req.on('data', chunk => { rawBody += chunk; });
  req.on('end', async () => {
    try {
      if (rawBody && req.headers['content-type'] && req.headers['content-type'].includes('application/json')) {
        req.body = JSON.parse(rawBody);
      } else {
        req.body = rawBody;
      }
    } catch (e) {
      req.body = rawBody;
    }

    const parsedUrl = new URL(req.url, `http://${req.headers.host || 'localhost'}`);
    const pathname = parsedUrl.pathname;

    // API Routes
    if (pathname === '/api/verify') {
      return verifyHandler(req, res);
    }
    if (pathname.startsWith('/api/admin')) {
      return adminHandler(req, res);
    }

    // Static files in /public
    let filePath = path.join(__dirname, 'public', pathname === '/' ? 'index.html' : pathname);
    fs.stat(filePath, (err, stats) => {
      if (!err && stats.isFile()) {
        const ext = path.extname(filePath).toLowerCase();
        const contentType = MIME_TYPES[ext] || 'application/octet-stream';
        res.writeHead(200, { 'Content-Type': contentType });
        fs.createReadStream(filePath).pipe(res);
      } else {
        const indexPath = path.join(__dirname, 'public', 'index.html');
        res.writeHead(200, { 'Content-Type': 'text/html' });
        fs.createReadStream(indexPath).pipe(res);
      }
    });
  });
});

if (require.main === module) {
  server.listen(PORT, () => {
    console.log(`[V-OPTIMIZER LICENSE SERVER] Running at http://localhost:${PORT}`);
    console.log(`Admin Panel: http://localhost:${PORT}`);
    console.log(`Verify Endpoint: http://localhost:${PORT}/api/verify`);
  });
}

module.exports = server;
