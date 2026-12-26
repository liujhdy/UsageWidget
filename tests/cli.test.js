// node --test tests/cli.test.js   codex / agy 命令调用与大小比例，使用模拟命令，不读取真实账号。
const test = require('node:test'), assert = require('node:assert/strict');
const fs = require('node:fs'), os = require('node:os'), path = require('node:path');
const { execFileSync } = require('node:child_process');
const EXE = path.resolve(process.env.EXE || path.join(__dirname, '../UsageWidget.exe'));
function run(general, sections, args) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'uwc-'));
  try {
    fs.copyFileSync(EXE, path.join(dir, 'UsageWidget.exe'));
    const all = { Codex: 'Enabled=0', Antigravity: 'Enabled=0', Muse: 'Enabled=0', DeepSeek: 'Enabled=0', Claude: 'Enabled=0', ...sections };
    fs.writeFileSync(path.join(dir, 'UsageWidget.ini'), '\ufeff' + `[General]\r\nLanguage=zh\r\n${general}\r\n` + Object.entries(all).map(([k, v]) => `[${k}]\r\n${v}\r\n`).join(''), 'utf16le');
    // USERPROFILE 指向空目录，确保回退路径也读不到真实登录信息
    execFileSync(path.join(dir, 'UsageWidget.exe'), [args, path.join(dir, 'out')], { env: { ...process.env, USERPROFILE: dir }, timeout: 40000 });
    return fs.readFileSync(path.join(dir, 'out'));
  } finally { fs.rmSync(dir, { recursive: true, force: true, maxRetries: 5, retryDelay: 100 }); }
}
const fake = (f, a = '') => `Enabled=1\r\nCommand="${process.execPath}" "${path.join(__dirname, f)}" ${a}`;
test('codex 命令查询额度', () => {
  assert.equal(run('', { Codex: fake('fake-codex.js', 'ok') }, '--dump').toString().trim(), 'Codex\tok\t5小时 77%\t\tplus\t每周 60%\t\tplus');
});
test('codex 命令失败或不存在时回退并说明原因', () => {
  for (const c of [fake('fake-codex.js', 'fail'), 'Enabled=1\r\nCommand=no-such-codex app-server']) assert.match(run('', { Codex: c }, '--dump').toString(), /^Codex\tfail\t无 auth\.json 令牌/);
});
test('大小比例按百分比缩放', () => {
  const width = (s) => run(`Scale=${s}`, { DeepSeek: 'Enabled=1\r\nApiKey=' }, '--render').readInt32LE(18);
  assert.deepEqual([50, 100, 150, 9999].map(width), [210, 420, 630, 1260]);
});
