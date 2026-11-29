import json
import pathlib
import socket
import ssl
import subprocess
import sys
import threading

binary = pathlib.Path(sys.argv[1]).resolve()
out = pathlib.Path(sys.argv[2]).resolve()
out.mkdir(exist_ok=False)


def openssl(*args):
    subprocess.run(
        ["openssl", *args],
        cwd=out,
        check=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )


openssl(
    "req",
    "-x509",
    "-newkey",
    "rsa:2048",
    "-nodes",
    "-days",
    "1",
    "-keyout",
    "ca.key",
    "-out",
    "ca.pem",
    "-subj",
    "/CN=Offline Test Root",
    "-addext",
    "basicConstraints=critical,CA:TRUE",
)
openssl(
    "req",
    "-new",
    "-newkey",
    "rsa:2048",
    "-nodes",
    "-keyout",
    "leaf.key",
    "-out",
    "leaf.csr",
    "-subj",
    "/CN=node.example",
)
(out / "extensions").write_text(
    "subjectAltName=DNS:node.example\nbasicConstraints=CA:FALSE\n"
    "keyUsage=digitalSignature,keyEncipherment\nextendedKeyUsage=serverAuth\n"
)
openssl(
    "x509",
    "-req",
    "-in",
    "leaf.csr",
    "-CA",
    "ca.pem",
    "-CAkey",
    "ca.key",
    "-CAcreateserial",
    "-days",
    "1",
    "-extfile",
    "extensions",
    "-out",
    "leaf.pem",
)
(out / "index").write_text("")
(out / "serial").write_text("1000\n")
(out / "ca.cnf").write_text(
    "[ca]\ndefault_ca=local\n[local]\ndatabase=index\nserial=serial\n"
    "new_certs_dir=.\ncertificate=ca.pem\nprivate_key=ca.key\n"
    "default_md=sha256\npolicy=policy\nx509_extensions=ext\n"
    "[policy]\ncommonName=supplied\n[ext]\nsubjectAltName=DNS:node.example\n"
    "basicConstraints=CA:FALSE\nkeyUsage=digitalSignature,keyEncipherment\n"
    "extendedKeyUsage=serverAuth\n"
)
openssl(
    "ca",
    "-batch",
    "-config",
    "ca.cnf",
    "-in",
    "leaf.csr",
    "-out",
    "expired.pem",
    "-startdate",
    "20200101000000Z",
    "-enddate",
    "20210101000000Z",
)
openssl(
    "req",
    "-x509",
    "-newkey",
    "rsa:2048",
    "-nodes",
    "-days",
    "1",
    "-keyout",
    "other.key",
    "-out",
    "other.pem",
    "-subj",
    "/CN=node.example",
    "-addext",
    "subjectAltName=DNS:node.example",
)


def trial(name, cert, host):
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(out / cert, out / ("other.key" if cert == "other.pem" else "leaf.key"))
    client, server = socket.socketpair()
    with client, server:
        def handshake():
            try:
                with ctx.wrap_socket(server, server_side=True):
                    pass
            except ssl.SSLError:
                pass  # An invalid client-facing certificate produces a TLS alert.
        server.settimeout(5)
        thread = threading.Thread(target=handshake)
        thread.start()
        try:
            run = subprocess.run([binary, str(client.fileno()), out / "ca.pem", host],
                                 pass_fds=[client.fileno()], capture_output=True, text=True, check=True, timeout=5)
        finally:
            client.close()
            thread.join(6)
        assert not thread.is_alive()
    print(name, json.dumps(json.loads(run.stdout)))

trial("valid", "leaf.pem", "node.example")
trial("wrong-host", "leaf.pem", "wrong.example")
trial("untrusted", "other.pem", "node.example")
trial("expired", "expired.pem", "node.example")
