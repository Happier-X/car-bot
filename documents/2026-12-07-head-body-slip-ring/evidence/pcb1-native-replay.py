"""Replay PCB1 native DRC on a fresh isolated copy (Python 3, local EDA MCP)."""
import hashlib
import json
from pathlib import Path
import shutil
import sys
import tempfile
import time
import urllib.request

SOURCE = Path("C:/code/car-bot/eda-project/bot")
EXPECTED = "58d2480c15a46d4dba6e4d3e5a67337b994da642efd845c38a9b5e1fb40e1763"
PCB = Path("pcb/PCB1.epcb2")
UUID = "48339909dc065e1a"
entries = []


def record(label, **fields):
    entry = dict(step=label, **fields)
    entries.append(entry)
    Path(sys.argv[1]).write_text(json.dumps(entries, ensure_ascii=False, indent=2) + "\n",
                                encoding="utf-8")
    print(label, flush=True)


def call(route, budget=25, **inputs):
    params = dict(name="lceda-pro.call", arguments=dict(path=route, input=inputs))
    payload = dict(jsonrpc="2.0", id=len(entries) + 1, method="tools/call", params=params)
    request = urllib.request.Request(
        "http://127.0.0.1:3030/mcp", json.dumps(payload).encode(),
        {"Content-Type": "application/json", "Accept": "application/json, text/event-stream"})
    started = time.monotonic()
    try:
        with urllib.request.urlopen(request, timeout=budget) as response:
            raw = json.load(response)
        result = json.loads(raw["result"]["content"][0]["text"]) if "result" in raw else raw
    except Exception as error:
        result = dict(error=type(error).__name__, detail=str(error))
    record(route, inputs=inputs, httpTimeoutS=budget,
           elapsedS=round(time.monotonic() - started, 3), response=result)
    return result.get("data") if result.get("ok") else None


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    assert digest(SOURCE / PCB) == EXPECTED
    attached = len(sys.argv) in (4, 5)
    cache_only = len(sys.argv) == 5 and sys.argv[4] == "--cache-only"
    copy = Path(sys.argv[2]).resolve().parent if attached else Path(tempfile.mkdtemp(prefix="carbot-pcb1-review-"))
    project = Path(sys.argv[2]).resolve() if attached else copy / "PCB1-rule-review.eprj3"
    assert not project.is_relative_to(SOURCE.resolve()), "Use an isolated copy"
    if not attached:
        for part in ("pcb", "sch", "panel"):
            shutil.copytree(SOURCE / part, copy / part)
        shutil.copy2(SOURCE / "bot.eprj3", project)
    assert digest(copy / PCB) == EXPECTED
    record("verified input", project=project.as_posix(), pcb_sha256=EXPECTED)
    try:
        for mode in ((False,) if attached else (True, False)):
            if attached:
                sessions = call("session.list") or []
                opened = next((item for item in sessions if item["sessionId"] == sys.argv[3]
                               and Path(item["path"]).resolve() == project
                               and item["status"] == "alive"), None)
            else:
                opened = call("open", budget=48, path=project.as_posix(), headless=mode)
            if not opened:
                continue
            session = opened["sessionId"]

            def invoke(code, timeout=22000):
                return call("invoke", budget=timeout / 1000 + 15,
                            session=session, code=code, timeout=timeout)

            probe = invoke('return 42;')
            if probe != 42:
                continue
            current = invoke('return await eda.dmt_Pcb.getCurrentPcbInfo();', timeout=60000)
            tab = (UUID + "@" + current["parentProjectUuid"] if current and current.get("uuid") == UUID
                   else invoke(f'return await eda.dmt_EditorControl.openDocument("{UUID}");', timeout=90000))
            if not isinstance(tab, str) or not tab.startswith(UUID + "@"):
                continue
            invoke(f'return await eda.dmt_EditorControl.activateDocument({json.dumps(tab)});')
            ready = invoke(f'return await eda.dmt_EditorControl.waitForDocumentReady({json.dumps(tab)},20000);',
                           timeout=30000)
            current = invoke('return await eda.dmt_Pcb.getCurrentPcbInfo();')
            if ready is not True or not current or current.get("uuid") != UUID:
                continue
            rule = invoke('return await eda.pcb_Drc.getCurrentRuleConfigurationName();')
            if rule != "自定义配置2":
                continue
            if not cache_only:
                call("doc.api", className="PCB_Drc", methodName="checkDetailed")
            guard = f'const pcb = await eda.dmt_Pcb.getCurrentPcbInfo(); if(pcb?.uuid !== "{UUID}") throw Error("wrong PCB"); '
            invoke(guard + 'return await eda.pcb_Drc.getDrcResult();')
            if cache_only:
                break
            detailed = invoke(guard + 'return await eda.pcb_Drc.checkDetailed({includeGroups:true});',
                              timeout=300000)
            invoke(guard + 'return await eda.pcb_Drc.getDrcResult();')
            if detailed is not None:
                break
    finally:
        record("hash after", source=digest(SOURCE / PCB), copy=digest(copy / PCB))


if __name__ == "__main__":
    main()
