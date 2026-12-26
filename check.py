"""Offline tests for the actual parser and protocol state machine. Python 3.9+."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess, shutil

source = (Path(__file__).resolve().parent / "UsageWidget.cpp").read_text(encoding="utf-8")
for forbidden in ("auth.json", ".credentials.json", "access_token", "AccessToken",
                  "api.anthropic.com", "chatgpt.com", "CLAUDE_CODE_OAUTH_TOKEN",
                  "raw_", 'L"Command"', 'L"ApiKey"', 'Command=', 'SessionsDir'):
    assert forbidden not in source, forbidden
assert source.count("WinHttpGet(") == 2 and 'WinHttpGet(L"api.deepseek.com"' in source
assert source.index('return StatusLine();') < source.index('LoadConfig();', source.index("int WINAPI wWinMain"))
assert source.count('Enabled=1') == 1 and '[Codex]\\r\\nEnabled=1' in source
parser = source[source.index("struct JVal {"):source.index("static std::wstring ToWide")]
logic = source.split("// BEGIN portable quota logic")[1].split("// END portable quota logic")[0]
test = r'''
#include <cassert>
#include <string>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <utility>
''' + parser + logic + r'''
int main() {
    using namespace Quota;
    const long long t = 1800000000;
    long long stamp = 0;
    JVal line;
    assert(Decode(R"({"session_id":"PRIVATE","rate_limits":{"five_hour":{"used_percentage":0,"resets_at":1800000100},"seven_day":{"used_percentage":87.25,"resets_at":1800500000}}})",line));
    auto windows = Claude(line,t);
    assert(windows.size()==2 && windows[0].used==0 && windows[1].minutes==10080);
    auto saved = Cache(windows,t);
    assert(saved.find("PRIVATE")==std::string::npos && saved.find("session_id")==std::string::npos);
    auto after = ReadCache(saved,t+101,stamp);
    assert(stamp==t && after.size()==1 && after[0].used==87.25);
    assert(ReadCache(saved,t+3601,stamp).empty());
    assert(ReadCache(saved,t-1,stamp).empty());
    assert(ReadCache(saved+"junk",t,stamp).empty());
    assert(ReadCache(Cache({},t),t,stamp).empty());
    JVal bad;
    assert(Decode(R"({"rate_limits":{"five_hour":{"used_percentage":110,"resets_at":1800000001},"seven_day":null}})",bad));
    assert(Claude(bad,t).empty());
    Rpc rpc;
    rpc.Line(R"({"id":2,"result":{}})",t);
    assert(rpc.step==Rpc::WaitInit);
    rpc.Line(R"({"id":1,"result":{"userAgent":"test"}})",t);
    rpc.Line(R"({"method":"account/rateLimits/updated","params":{}})",t);
    rpc.Line("not a response",t);
    assert(rpc.step==Rpc::WaitQuota);
    Rpc failure=rpc, fallback=rpc, expired=rpc;
    rpc.Line(R"({"id":2,"result":{"rateLimits":{},"rateLimitsByLimitId":{"codex":{"primary":{"windowDurationMins":300,"usedPercent":25,"resetsAt":1800010000},"secondary":{"windowDurationMins":10080,"usedPercent":100,"resetsAt":1800020000}}}}})",t);
    assert(rpc.step==Rpc::Done && rpc.windows.size()==2 && rpc.windows[0].used==25 && rpc.windows[1].used==100);
    failure.Line(R"({"id":2,"error":{"code":-1}})",t);
    assert(failure.step==Rpc::Failed);
    fallback.Line(R"({"id":2,"result":{"rateLimits":{"primary":{"windowDurationMins":15,"usedPercent":30,"resetsAt":1800000600},"secondary":null}}})",t);
    assert(fallback.step==Rpc::Done && fallback.windows[0].minutes==15);
    expired.Line(R"({"id":2,"result":{"rateLimits":{"primary":{"windowDurationMins":15,"usedPercent":30,"resetsAt":1799999999}}}})",t);
    assert(expired.step==Rpc::Failed);
    JVal initMsg;
    assert(Decode(init, initMsg) && initMsg.get("method")->s=="initialize");
    std::string wire(request);
    JVal ready, query;
    assert(Decode(wire.substr(0,wire.find('\n')),ready) && ready.get("method")->s=="initialized");
    assert(Decode(wire.substr(wire.find('\n')+1),query) && query.get("method")->s=="account/rateLimits/read");
}
'''
with TemporaryDirectory() as work:
    path = Path(work)
    (path / "test.cpp").write_text(test, encoding="utf-8")
    if shutil.which("cl"):
        cmd = ["cl", "/nologo", "/std:c++17", "/utf-8", "/EHsc", "test.cpp"]
    else:
        cmd = ["g++", "-std=c++17", "-Wall", "test.cpp", "-o", "test.exe"]
    subprocess.run(cmd, cwd=work, check=True)
    subprocess.run([str(path / "test.exe")], cwd=work, check=True)
print("PASS - source checks, Codex RPC, Claude filtering and cache expiry")
