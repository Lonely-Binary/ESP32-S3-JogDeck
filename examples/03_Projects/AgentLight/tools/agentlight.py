#!/usr/bin/env python3
"""AgentLight: tells a JogDeck what your AI coding agent is doing.

Claude Code and Codex run this script at every step of their work (their
"hooks"). It reads what the agent says on stdin, makes a short event of it
(project, state, the tool and its file or command) and sends that to JogDeck
over your Wi-Fi. It never waits long, never stops the agent and never fails:
if JogDeck is not there, nothing happens.

    python3 agentlight.py install [--host 192.168.1.23:8080] [--claude] [--codex] [--codex-notify]
    python3 agentlight.py uninstall
    python3 agentlight.py test       show a few sample states on JogDeck
    python3 agentlight.py status     what JogDeck shows now

    python3 agentlight.py hook --agent claude|codex    (run by the agent, JSON on stdin)
    python3 agentlight.py notify '<json>'              (Codex's older "notify" setting)

Only Python 3's own library is used. Settings live in ~/.agentlight/config.json:
    {"host": "192.168.1.23:8080", "text": true}
"text": false keeps your prompts off the network (JogDeck then shows no task line).
Part of the JogDeck AgentLight project (MIT License, Lonely Binary).
"""
import json
import os
import re
import shlex
import shutil
import sys
import threading
import time
import urllib.request

HOME = os.path.expanduser("~")
DIR = os.path.join(HOME, ".agentlight")
CONFIG = os.path.join(DIR, "config.json")
SCRIPT = os.path.join(DIR, "agentlight.py")
DEFAULT_HOST = "jogdeck.local:8080"
MARK = "agentlight.py"            # how our hook entries are recognised


# ── Settings and sending ─────────────────────────────────────────────────────
def config():
    try:
        with open(CONFIG) as f:
            c = json.load(f)
            return c if isinstance(c, dict) else {}
    except Exception:
        return {}


def hosts():
    h = os.environ.get("AGENTLIGHT_HOST") or config().get("host") or DEFAULT_HOST
    out = [h]
    if h != DEFAULT_HOST:
        out.append(DEFAULT_HOST)            # the address changed? JogDeck's name still works
    return out


def post(event, deadline=2.0):
    """Send one event. Gives up after `deadline` seconds in all (a name lookup that hangs included)."""
    body = json.dumps(event, separators=(",", ":")).encode()
    result = []

    def send():
        for h in hosts():
            try:
                req = urllib.request.Request("http://%s/api/agent" % h, data=body,
                                             headers={"Content-Type": "application/json"})
                with urllib.request.urlopen(req, timeout=deadline) as r:
                    result.append(r.status == 200)
                    return
            except Exception:
                continue

    t = threading.Thread(target=send, daemon=True)
    t.start()
    t.join(deadline)
    return bool(result and result[0])


def get_status(timeout=3):
    for h in hosts():
        try:
            with urllib.request.urlopen("http://%s/api/agent" % h, timeout=timeout) as r:
                return h, json.loads(r.read().decode())
        except Exception:
            continue
    return None, None


# ── Turning what the agent says into an event ────────────────────────────────
ASCII = str.maketrans({"\u2014": "-", "\u2013": "-", "\u2018": "'", "\u2019": "'", "\u201c": '"', "\u201d": '"',
                       "\u2026": "...", "\u00a0": " ", "\u2192": "->"})


def short(s, n=90):
    """One line, at most n characters, in plain ASCII where it is easy (the screen has no other letters)."""
    s = " ".join(str(s or "").translate(ASCII).split())
    return s if len(s) <= n else s[:n - 1] + "~"


def prompt_text(p, n=80):
    """The prompt for the screen: no harness tags (<task-notification> ...), and
    nothing at all when it is mostly not ASCII (the screen's fonts have no
    Chinese, Japanese ... letters; "???????" helps no one)."""
    if not isinstance(p, str) or p.lstrip().startswith("<"):
        return ""
    p = re.sub(r"<([A-Za-z][\w:-]*)\b[^>]*>.*?</\1\s*>", " ", p, flags=re.S)
    p = re.sub(r"</?[A-Za-z][\w:-]*\b[^>]*>", " ", p)
    p = str(p).translate(ASCII)
    other = sum(1 for c in p if ord(c) > 126)
    ascii_ = sum(1 for c in p if 32 < ord(c) < 127)
    if other and (ascii_ < 4 or other * 2 > ascii_):
        return ""
    return short("".join(c for c in p if ord(c) < 127), n)


def project_root(cwd):
    """The folder of the git repository that holds cwd, else cwd itself."""
    d = cwd
    for _ in range(12):
        if os.path.exists(os.path.join(d, ".git")):
            return d
        up = os.path.dirname(d)
        if up == d:
            break
        d = up
    return cwd


def rel(path, root):
    if not path:
        return ""
    path = str(path)
    try:
        if root and os.path.isabs(path):
            r = os.path.relpath(path, root)
            if not r.startswith(".."):
                return r
    except ValueError:
        pass
    return path


def patch_files(text):
    """The files named in a Codex apply_patch: *** Update File: path"""
    return re.findall(r"^\*\*\* (?:Update|Add|Delete) File: (.+?)\s*$", text or "", re.M)


def all_strings(v):
    if isinstance(v, str):
        yield v
    elif isinstance(v, dict):
        for x in v.values():
            yield from all_strings(x)
    elif isinstance(v, list):
        for x in v:
            yield from all_strings(x)


def tool_step(name, inp, root):
    """(verb, target, files) for one tool call, or None for tools not worth showing."""
    inp = inp if isinstance(inp, dict) else {}
    n = name or ""
    if n in ("Bash", "PowerShell", "shell", "exec_command", "local_shell", "Monitor"):
        cmd = inp.get("command", "")
        if isinstance(cmd, list):
            cmd = " ".join(str(c) for c in cmd)
            cmd = re.sub(r"^(bash|zsh|sh) -lc ", "", cmd)
        cmd = str(cmd).strip().splitlines()[0] if str(cmd).strip() else ""
        return "RUN", short(cmd), []
    if n in ("Edit", "MultiEdit", "Write", "NotebookEdit"):
        p = rel(inp.get("file_path") or inp.get("notebook_path"), root)
        return ("WRITE" if n == "Write" else "EDIT"), p, [p] if p else []
    if n == "apply_patch" or any("*** Begin Patch" in s for s in all_strings(inp)):
        files = []
        for s in all_strings(inp):
            files += patch_files(s)
        files = [rel(f, root) for f in files]
        t = files[0] if files else "patch"
        if len(files) > 1:
            t += " +%d" % (len(files) - 1)
        return "EDIT", t, files
    if n in ("Read", "NotebookRead", "LSP"):
        return "READ", rel(inp.get("file_path") or inp.get("notebook_path") or inp.get("path"), root), []
    if n in ("Grep", "Glob"):
        return "FIND", short(inp.get("pattern", ""), 60), []
    if n == "WebFetch":
        return "WEB", short(re.sub(r"^https?://", "", str(inp.get("url", ""))), 60), []
    if n == "WebSearch":
        return "WEB", short(inp.get("query", ""), 60), []
    if n in ("Agent", "Task"):
        return "TASK", short(inp.get("description") or inp.get("prompt") or inp.get("name") or "", 60), []
    if n == "Skill":
        return "SKILL", short(inp.get("skill") or inp.get("name") or "", 60), []
    if n in ("AskUserQuestion", "ExitPlanMode"):
        return None
    if n.startswith("mcp__"):
        parts = n.split("__")
        return "TOOL", short(": ".join(p for p in parts[1:] if p), 60), []
    if n in ("TodoWrite", "TaskCreate", "TaskUpdate", "TaskList", "TaskGet", "TaskStop", "update_plan",
             "ToolSearch", "ListAgents", "SendMessage", "SendUserFile", "ScheduleWakeup"):
        return None
    return "TOOL", short(n, 40), []


def question_text(inp):
    """What AskUserQuestion / ExitPlanMode want from you."""
    try:
        qs = inp.get("questions")
        if isinstance(qs, list) and qs and isinstance(qs[0], dict):
            return "ASK  " + short(qs[0].get("question", ""), 80)
    except Exception:
        pass
    return "ASK  Plan ready for review" if "plan" in inp else "ASK  A question for you"


def event_from_hook(d, agent):
    """One hook's stdin (Claude Code or Codex, the same shape) as a JogDeck event, or None."""
    if not isinstance(d, dict):
        return None
    name = d.get("hook_event_name") or ""
    cwd = d.get("cwd") or os.getcwd()
    root = project_root(cwd)
    ev = {"id": str(d.get("session_id") or d.get("thread-id") or "default")[:40], "agent": agent,
          "project": os.path.basename(root.rstrip("/\\")) or root}
    tool, inp = d.get("tool_name"), d.get("tool_input")
    send_text = config().get("text", True)

    if name == "SessionStart":
        ev["state"] = "idle"
    elif name == "UserPromptSubmit":
        ev.update(state="thinking", new=True, text=prompt_text(d.get("prompt")) if send_text else "")
    elif name == "PreToolUse":
        if tool in ("AskUserQuestion", "ExitPlanMode"):
            ev.update(state="waiting", text=question_text(inp if isinstance(inp, dict) else {}))
        else:
            step = tool_step(tool, inp, root)
            if not step:
                return None
            ev.update(state="working", verb=step[0], target=step[1])
            if step[2]:
                ev["paths"] = step[2][:8]
    elif name == "PermissionRequest":
        step = tool_step(tool, inp, root) or ("ASK", tool or "", [])
        ev.update(state="waiting", verb=step[0], target=step[1] or (tool or ""))
    elif name in ("PostToolUse", "PostToolUseFailure"):
        ev["state"] = "thinking"
    elif name == "Notification":
        kind = d.get("notification_type") or ""
        if kind not in ("permission_prompt", "elicitation_dialog"):
            return None
        ev.update(state="waiting", text=short(d.get("message") or "Permission needed", 80))
    elif name == "Stop":
        ev["state"] = "done"
    elif name == "StopFailure":
        ev.update(state="error", text=short(d.get("error") or d.get("error_details") or "API error", 80))
    elif name == "Interrupt":
        ev["state"] = "idle"
    elif name == "PreCompact":
        ev.update(state="working", verb="COMPACT", target="the conversation")
    elif name == "SessionEnd":
        ev["state"] = "end"
    else:
        return None
    return ev


def stamp(ev):
    ev["t"] = int(time.time() * 1000)
    lt = time.localtime()
    ev["tz"] = int((lt.tm_gmtoff if hasattr(lt, "tm_gmtoff") else -time.timezone) // 60)
    return ev


def cmd_hook(args):
    agent = "codex" if "codex" in args else "claude"
    try:
        raw = sys.stdin.read(4 * 1024 * 1024)
        ev = event_from_hook(json.loads(raw), agent)
        if ev:
            post(stamp(ev))
    except Exception:
        pass
    return 0                                  # never fails the hook


def cmd_notify(args):
    """Codex's older notify setting: the JSON is the last argument; only turn-complete."""
    try:
        d = json.loads(args[-1])
        if d.get("type") != "agent-turn-complete":
            return 0
        cwd = d.get("cwd") or os.getcwd()
        root = project_root(cwd)
        post(stamp({"id": str(d.get("thread-id") or "codex")[:40], "agent": "codex",
                    "project": os.path.basename(root.rstrip("/\\")) or root, "state": "done"}))
    except Exception:
        pass
    return 0


# ── Installing the hooks ─────────────────────────────────────────────────────
CLAUDE_EVENTS = ["SessionStart", "UserPromptSubmit", "PreToolUse", "PermissionRequest", "PostToolUse",
                 "PostToolUseFailure", "Notification", "Stop", "StopFailure", "Interrupt", "PreCompact", "SessionEnd"]
CODEX_EVENTS = ["SessionStart", "UserPromptSubmit", "PreToolUse", "PermissionRequest", "PostToolUse", "Stop",
                "Interrupt", "PreCompact", "SessionEnd"]
TOOL_EVENTS = ("PreToolUse", "PermissionRequest", "PostToolUse", "PostToolUseFailure")


def quote(s):
    return '"%s"' % s if os.name == "nt" else shlex.quote(s)     # cmd.exe knows only double quotes


def hook_command(agent):
    py = sys.executable or "python3"
    return "%s %s hook --agent %s" % (quote(py), quote(SCRIPT), agent)


def backup(path):
    """Keep the file as it was before AgentLight first touched it (a second install keeps that copy)."""
    if os.path.exists(path):
        b = path + ".agentlight-backup"
        if not os.path.exists(b):
            shutil.copy2(path, b)
        return b
    return None


def strip_ours(hooks):
    """Take our entries out of a Claude Code "hooks" object (others are kept)."""
    for ev in list(hooks.keys()):
        groups = hooks.get(ev)
        if not isinstance(groups, list):
            continue
        keep = []
        for g in groups:
            if isinstance(g, dict) and isinstance(g.get("hooks"), list):
                g["hooks"] = [h for h in g["hooks"] if MARK not in str(h.get("command", ""))]
                if not g["hooks"]:
                    continue
            keep.append(g)
        if keep:
            hooks[ev] = keep
        else:
            del hooks[ev]


def claude_settings_path():
    base = os.environ.get("CLAUDE_CONFIG_DIR") or os.path.join(HOME, ".claude")
    return os.path.join(base, "settings.json")


def install_claude(remove=False):
    path = claude_settings_path()
    data = {}
    if os.path.exists(path):
        with open(path) as f:
            text = f.read()
        data = json.loads(text) if text.strip() else {}
    hooks = data.setdefault("hooks", {})
    strip_ours(hooks)
    if not remove:
        for ev in CLAUDE_EVENTS:
            entry = {"hooks": [{"type": "command", "command": hook_command("claude"), "async": True, "timeout": 10}]}
            if ev in TOOL_EVENTS:
                entry = {"matcher": "*", **entry}
            hooks.setdefault(ev, []).append(entry)
    if not hooks:
        del data["hooks"]
    b = backup(path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w") as f:
        json.dump(data, f, indent=2)
        f.write("\n")
    os.replace(tmp, path)
    return path, b


CODEX_BEGIN, CODEX_END = "# >>> JogDeck AgentLight >>>", "# <<< JogDeck AgentLight <<<"


def install_codex(remove=False, notify=False):
    path = os.path.join(os.environ.get("CODEX_HOME") or os.path.join(HOME, ".codex"), "config.toml")
    text = open(path).read() if os.path.exists(path) else ""
    text = re.sub(r"\n?" + re.escape(CODEX_BEGIN) + r".*?" + re.escape(CODEX_END) + r"\n?", "\n", text, flags=re.S)
    text = re.sub(r"(?m)^notify = \[.*" + re.escape(MARK) + r".*\]  # JogDeck AgentLight\n", "", text)
    if not remove:
        cmd = hook_command("codex")
        block = [CODEX_BEGIN, "# Codex runs these after you trust them: type /hooks in Codex once."]
        for ev in CODEX_EVENTS:
            block.append("[[hooks.%s]]" % ev)
            if ev in TOOL_EVENTS:
                block.append('matcher = "*"')
            block.append("[[hooks.%s.hooks]]" % ev)
            block.append('type = "command"')
            block.append("command = %s" % json.dumps(cmd))
            block.append("async = true")
            block.append("timeout = 10")
        block.append(CODEX_END)
        text = text.rstrip("\n") + ("\n\n" if text.strip() else "") + "\n".join(block) + "\n"
        if notify and not re.search(r"(?m)^notify\s*=", text):
            py = (sys.executable or "python3").replace("\\", "/")
            line = 'notify = [%s, %s, "notify"]  # JogDeck AgentLight\n' % (json.dumps(py), json.dumps(SCRIPT.replace("\\", "/")))
            text = line + text                     # a top-level key: before every [table]
    b = backup(path)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text.lstrip("\n"))
    return path, b


def copy_self(host):
    os.makedirs(DIR, exist_ok=True)
    me = os.path.abspath(__file__) if "__file__" in globals() else None
    if me and os.path.exists(me) and os.path.abspath(me) != os.path.abspath(SCRIPT):
        shutil.copy2(me, SCRIPT)
    c = config()
    if host:
        c["host"] = host
    c.setdefault("text", True)
    with open(CONFIG, "w") as f:
        json.dump(c, f, indent=2)
        f.write("\n")


def opt(args, name):
    if name in args:
        i = args.index(name)
        return args[i + 1] if i + 1 < len(args) else None
    return None


def cmd_install(args):
    host = opt(args, "--host")
    if host:
        host = re.sub(r"^https?://", "", host).rstrip("/")
        if ":" not in host:
            host += ":8080"
    copy_self(host)
    want_claude = "--claude" in args or ("--codex" not in args and os.path.isdir(os.path.dirname(claude_settings_path())))
    codex_dir = os.environ.get("CODEX_HOME") or os.path.join(HOME, ".codex")
    want_codex = "--codex" in args or "--codex-notify" in args or ("--claude" not in args and os.path.isdir(codex_dir))
    print("AgentLight: JogDeck at %s" % (config().get("host") or DEFAULT_HOST))
    done = False
    if want_claude:
        p, b = install_claude()
        print("  Claude Code: hooks added to %s%s" % (p, " (old one kept as %s)" % b if b else ""))
        done = True
    if want_codex:
        p, b = install_codex(notify="--codex-notify" in args)
        print("  Codex: hooks added to %s%s" % (p, " (old one kept as %s)" % b if b else ""))
        print("         In Codex, type /hooks once and trust them.")
        done = True
    if not done:
        print("  Found neither ~/.claude nor ~/.codex. Run again with --claude or --codex.")
    ok = post(stamp({"id": "agentlight-setup", "agent": "claude", "project": "AgentLight", "state": "done"}))
    print("  JogDeck %s." % ("answered: it shows DONE" if ok else "did not answer (is it on the same Wi-Fi?)"))
    if ok:
        post(stamp({"id": "agentlight-setup", "state": "end"}))
    print("Start a new Claude Code or Codex session to use it. Undo: python3 %s uninstall" % SCRIPT)
    return 0


def cmd_uninstall(args):
    if os.path.exists(claude_settings_path()):
        print("Claude Code: removed from %s" % install_claude(remove=True)[0])
    codex = os.path.join(os.environ.get("CODEX_HOME") or os.path.join(HOME, ".codex"), "config.toml")
    if os.path.exists(codex):
        print("Codex: removed from %s" % install_codex(remove=True)[0])
    return 0


def cmd_test(args):
    sid, steps = "agentlight-test", [
        ({"state": "thinking", "new": True, "text": "Add a --json output flag"}, 2.5),
        ({"state": "working", "verb": "READ", "target": "src/cli/main.ts"}, 2),
        ({"state": "working", "verb": "EDIT", "target": "src/cli/main.ts", "paths": ["src/cli/main.ts"]}, 2),
        ({"state": "working", "verb": "RUN", "target": "npm test -- --watch=false"}, 2.5),
        ({"state": "waiting", "verb": "RUN", "target": "git push origin main"}, 5),
        ({"state": "thinking"}, 2),
        ({"state": "done"}, 4),
        ({"state": "end"}, 0),
    ]
    for ev, wait in steps:
        ok = post(stamp(dict(ev, id=sid, agent="claude", project="agentlight-test")))
        print("%-8s %s" % (ev["state"], "ok" if ok else "no answer from JogDeck"))
        if not ok:
            return 1
        time.sleep(wait)
    return 0


def cmd_status(args):
    h, s = get_status()
    if not s:
        print("No answer from JogDeck (%s)." % ", ".join(hosts()))
        return 1
    print("JogDeck at %s: %s %s" % (h, s.get("app"), s.get("version")))
    for x in s.get("sessions", []):
        print("  %-8s %-6s %-20s %s %s" % (x.get("state"), x.get("agent"), x.get("project"), x.get("verb", ""),
                                            x.get("target", x.get("text", ""))))
    return 0


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 0
    cmd, args = argv[1], argv[2:]
    fn = {"hook": cmd_hook, "notify": cmd_notify, "install": cmd_install, "uninstall": cmd_uninstall,
          "test": cmd_test, "status": cmd_status}.get(cmd)
    if not fn:
        print(__doc__)
        return 0 if cmd in ("-h", "--help", "help") else 2
    return fn(args)


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except KeyboardInterrupt:
        sys.exit(1)
