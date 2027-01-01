// 模拟 `codex app-server`：FAKE=fail 时返回错误
const send = (o) => process.stdout.write(JSON.stringify(o) + '\n');
require('node:readline').createInterface({ input: process.stdin }).on('line', (l) => {
  const m = JSON.parse(l), at = Math.floor(Date.now() / 1000) + 3600;
  if (m.method === 'initialize') { send({ method: 'noise', params: {} }); send({ id: m.id, result: {} }); }
  if (m.method !== 'account/rateLimits/read') return;
  if (process.argv[2] === 'fail') return send({ id: m.id, error: { message: 'not logged in' } });
  const w = (usedPercent, windowDurationMins) => ({ usedPercent, windowDurationMins, resetsAt: at });
  send({ id: m.id, result: { rateLimits: { primary: w(23, 300), secondary: w(40, 10080), planType: 'plus' } } });
}).on('close', () => process.exit());
