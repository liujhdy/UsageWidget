const http = require('node:http');
const KEY = 'sk-test-123';
// 模拟站点：第一段路径选择场景，例如 /ok/v1/usage
function start() {
  const hits = [];
  const server = http.createServer((req, res) => {
    hits.push({ url: req.url, auth: req.headers.authorization });
    const json = (code, body) => { res.writeHead(code, { 'content-type': 'application/json' }); res.end(JSON.stringify(body)); };
    const [, scene, ...rest] = req.url.split('/');
    if (scene === 'html') { res.end('<html>login</html>'); return; }
    if (scene === 'slow') return;
    if (scene === 'big') { res.end('x'.repeat(2 * 1024 * 1024)); return; }
    if (scene === 'jump') { res.writeHead(302, { location: '/ok/v1/usage' }); res.end(); return; }
    if (req.headers.authorization !== `Bearer ${KEY}`) return json(401, { error: { message: `bad key ${req.headers.authorization}` } });
    const path = rest.join('/');
    if (path === 'v1/usage') {
      if (scene === 'nested') return json(200, { quota: { remaining: '8.5', unit: 'CNY' } });
      if (scene === 'balance') return json(200, { balance: 0 });
      if (scene === 'inactive') return json(200, { is_active: false, remaining: 3 });
      if (scene === 'low') return json(200, { remaining: 0.82, unit: 'USD' });
      if (scene === 'empty') return json(200, { hello: 1 });
      return json(200, { is_active: true, remaining: 12.34, unit: 'USD' });
    }
    if (path === 'api/user/quota') {
      if (scene === 'fail') return json(200, { success: false, message: '令牌已过期' });
      return json(200, { success: true, data: { group: 'vip', quota: 5000000, used_quota: 1000000 } });
    }
    json(404, {});
  });
  return new Promise((r) => server.listen(0, '127.0.0.1', () => r({
    hits, url: `http://127.0.0.1:${server.address().port}`,
    close: () => { server.closeAllConnections(); server.close(); },
  })));
}
module.exports = { start, KEY };
