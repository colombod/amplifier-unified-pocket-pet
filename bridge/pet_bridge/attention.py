"""Private, binding-scoped delivery from the gateway to a silent Pocket Pet."""
from __future__ import annotations

import argparse
from contextlib import contextmanager
import hashlib
import os
from pathlib import Path
import re
import sqlite3
import stat
import sys
import time

ROUTE = "/pocket/attention"
_ID = re.compile(r"[a-zA-Z0-9_.-]{1,80}\Z")
TTL = 7 * 86400
LIMIT = 256


def scope(binding_id: str, session_id: str) -> str:
    return hashlib.sha256((binding_id + "\0" + session_id).encode()).hexdigest()


@contextmanager
def database(root: Path):
    st = root.lstat()
    if (not stat.S_ISDIR(st.st_mode) or root.resolve() != root or
            st.st_uid != os.getuid() or st.st_mode & 0o077):
        raise ValueError("a private gateway state directory is required")
    path = root / "pocket-attention.sqlite3"
    fd = os.open(path, os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW, 0o600)
    try:
        info = os.fstat(fd)
        if not stat.S_ISREG(info.st_mode) or info.st_mode & 0o077 or info.st_uid != os.getuid() or info.st_nlink != 1:
            raise ValueError("invalid attention store")
    finally:
        os.close(fd)
    db = sqlite3.connect(path, timeout=1)
    try:
        with db:
            db.execute("""CREATE TABLE IF NOT EXISTS inbox
                (seq INTEGER PRIMARY KEY AUTOINCREMENT,scope TEXT,item TEXT,rev INTEGER,
                 kind TEXT,body TEXT,receipt TEXT,seen INTEGER,updated INTEGER,UNIQUE(scope,item))""")
            db.execute("DELETE FROM inbox WHERE updated < ?", (int(time.time()) - TTL,))
            yield db
    finally:
        db.close()


def publish(db, target: str, item: str, revision: int, kind: str, body: str) -> None:
    if not _ID.fullmatch(item) or not 1 <= revision <= 2147483647 or kind not in ("question", "reply"):
        raise ValueError("invalid attention identity")
    body = " ".join(body.split())
    if not body or any(ord(c)<32 for c in body) or len(body.encode()) > 1600:
        raise ValueError("message must fit 1600 UTF-8 bytes")
    if kind == "question":
        item = "question-"+item
    row = db.execute("SELECT rev FROM inbox WHERE scope=? AND item=?", (target,item)).fetchone()
    if row and row[0] >= revision:
        return
    if not row and db.execute("SELECT COUNT(*) FROM inbox").fetchone()[0] >= LIMIT:
        raise ValueError("attention inbox full")
    receipt = hashlib.sha256(f"{target}/{item}/{revision}".encode()).hexdigest()
    db.execute("""INSERT INTO inbox(scope,item,rev,kind,body,receipt,seen,updated) VALUES(?,?,?,?,?,?,0,?)
        ON CONFLICT(scope,item) DO UPDATE SET rev=excluded.rev,kind=excluded.kind,body=excluded.body,
        receipt=excluded.receipt,seen=0,updated=excluded.updated WHERE excluded.rev>inbox.rev""",
        (target,item,revision,kind,body,receipt,int(time.time())))


def next_message(db, target: str, dismiss: str | None = None):
    if dismiss is not None:
        if not re.fullmatch("[0-9a-f]{64}", dismiss):
            raise ValueError("invalid receipt")
        db.execute("UPDATE inbox SET seen=1,body='' WHERE scope=? AND receipt=?", (target,dismiss))
    row = db.execute("SELECT kind,body,receipt FROM inbox WHERE scope=? AND seen=0 ORDER BY seq LIMIT 1", (target,)).fetchone()
    return dict(zip(("kind","text","receipt"), row)) if row else None


def main() -> None:
    parser = argparse.ArgumentParser(description="Publish a question to the paired pet. Read question text from stdin.")
    for name in ("state-root","binding-id","session-id","question-id"):
        parser.add_argument("--"+name, required=True)
    parser.add_argument("--revision",required=True,type=int)
    a = parser.parse_args()
    text = sys.stdin.read(1601)
    if len(text.encode()) > 1600:
        parser.error("question exceeds 1600 UTF-8 bytes")
    with database(Path(a.state_root)) as db:
        publish(db, scope(a.binding_id,a.session_id), a.question_id, a.revision,"question",text)


if __name__ == "__main__":
    main()
