// node tests/manager.test.js [exe] [截图目录]
const path = require('node:path'), fs = require('node:fs');
const { spawn } = require('node:child_process');
const mock = require('./mock-site');
(async () => {
  const srv = await mock.start();
  const shots = path.resolve(process.argv[3] || path.join(__dirname, 'shots')); fs.mkdirSync(shots, { recursive: true });
  const exe = path.resolve(process.argv[2] || path.join(__dirname, '../UsageWidget.exe'));
  spawn('powershell', ['-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', path.join(__dirname, 'manager.ps1'), '-Exe', exe, '-Url', srv.url, '-Key', mock.KEY, '-Shots', shots], { stdio: 'inherit' })
    .on('exit', (c) => { srv.close(); process.exitCode = c; });
})();
