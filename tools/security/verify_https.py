#!/usr/bin/env python3
"""Local TLS identity, path, purpose, name-constraint and revocation oracle.
Ephemeral certificates; no public network or CA changes.

Every fixture is a loopback TLS server with a certificate made in a temporary
directory, and every decision is made twice: by Python's verifying `ssl`
client, and by Litebird's CLI. A rejection must be a certificate failure with
no HTTP byte reaching the server, so an unrelated CLI error cannot pass; an
acceptance must render the marker the fixture served.
"""
from __future__ import annotations

import argparse
import base64
import contextlib
import datetime
import http.client
import os
import re
from pathlib import Path
import select
import socket
import ssl
import subprocess
import tempfile
import textwrap
import threading
import urllib.parse
import urllib.request

MARKER = b"LITEBIRD_TLS_VERIFIED"


def openssl(*arguments: str) -> None:
    """One openssl invocation in the fixture directory; a failure is a failure of the run."""
    result = subprocess.run(['openssl', *arguments], capture_output=True, timeout=30)
    if result.returncode != 0:
        raise RuntimeError(f'openssl {" ".join(arguments)}: '
                           f'{result.stderr.decode(errors="replace")[:800]}')


# ---------------------------------------------------------------------------
# A tiny two-level PKI
# ---------------------------------------------------------------------------
#
# `openssl req -x509` writes a self-signed root; everything else is signed by
# `openssl ca`, which is the only one of the two that takes explicit dates —
# a certificate that expired in 2020, or one that is not valid until 2099,
# cannot be made any other way. Each issuer gets its own database in the
# temporary directory, and `unique_subject = no`: two fixtures are both
# `CN=localhost`, and a CA database that refuses a repeated subject would
# fail the third leaf.


_CONFIGS: dict[tuple[str, str], Path] = {}


def ca_config(root: Path, issuer: str, cert: Path, key: Path) -> Path:
    """Each issuer's database is made once: `openssl ca` owns the serial and the index after that.

    The policy names the DN fields `openssl ca` copies from a CSR into the
    certificate it signs: `commonName` as always, and since Phase 1324
    `organizationName` optionally, so a subject built for a `dirName` name
    constraint (`/O=Example Test/CN=localhost`) keeps its O instead of
    being signed down to CN alone. Every CSR before then is CN-only, so
    no existing fixture's subject changes. The fields are listed
    organization-first because `openssl ca` signs the DN in policy order,
    and a `dirName` subtree matches a leading sequence of the subject DN:
    an O-first subject is the DN those constraints are written against.
    """
    if (str(root), issuer) in _CONFIGS:
        return _CONFIGS[(str(root), issuer)]
    config = root / f'ca-{issuer}.cnf'
    index = root / f'index-{issuer}.txt'
    serial = root / f'serial-{issuer}'
    index.touch()
    serial.write_text('1000\n')
    (root / f'index-{issuer}.txt.attr').write_text('unique_subject = no\n')
    config.write_text(
        '[ ca ]\n'
        'default_ca = CA_default\n'
        '[ CA_default ]\n'
        f'dir = {root}\n'
        f'database = {index}\n'
        f'serial = {serial}\n'
        f'new_certs_dir = {root}\n'
        f'certificate = {cert}\n'
        f'private_key = {key}\n'
        'default_md = sha256\n'
        'policy = policy_any\n'
        'email_in_dn = no\n'
        'unique_subject = no\n'
        '[ policy_any ]\n'
        'organizationName = optional\n'
        'commonName = supplied\n')
    _CONFIGS[(str(root), issuer)] = config
    return config


def revoke_and_bundle(root: Path, issuer: str, issuer_pair: tuple[Path, Path],
                      certificate: Path) -> Path:
    """Revoke one issued certificate and package its issuer's CRL with the trust anchor."""
    config = ca_config(root, issuer, *issuer_pair)
    openssl('ca', '-batch', '-config', str(config), '-revoke', str(certificate),
            '-crl_reason', 'keyCompromise')
    crl = root / f'{issuer}-revoked.crl.pem'
    openssl('ca', '-batch', '-config', str(config), '-gencrl', '-crldays', '2', '-out', str(crl))
    bundle = root / f'{issuer}-trust-with-crl.pem'
    bundle.write_bytes(issuer_pair[0].read_bytes() + crl.read_bytes())
    return bundle


def dated_crl(root: Path, issuer: str, issuer_pair: tuple[Path, Path],
              name: str, last_update: datetime.datetime,
              next_update: datetime.datetime) -> Path:
    """A CRL whose own validity window is the one asked for.

    `openssl ca -gencrl -crldays N` can only say "N days from now", so every
    CRL this harness made before was good for the next two days: a CRL that
    expired yesterday, and one that is not valid until tomorrow, were not
    fixtures that could be built at all. OpenSSL 3.0 writes the two dates of
    the CRL itself with `-crl_lastupdate` and `-crl_nextupdate`, and the
    window is then signed into the CRL as it is written — a CRL whose dates
    were patched afterwards would fail the signature check instead, which is
    a different code and a different fault.

    The dates are `YYYYMMDDHHMMSSZ`, the form OpenSSL takes for both.
    """
    config = ca_config(root, issuer, *issuer_pair)
    crl = root / name
    openssl('ca', '-batch', '-config', str(config), '-gencrl',
            '-crl_lastupdate', last_update.strftime('%Y%m%d%H%M%SZ'),
            '-crl_nextupdate', next_update.strftime('%Y%m%d%H%M%SZ'),
            '-out', str(crl))
    return crl


def _der_length(data: bytes, offset: int) -> tuple[int, int]:
    """Length and header end of one DER TLV at `offset`."""
    first = data[offset]
    if first & 0x80:
        count = first & 0x7F
        return int.from_bytes(data[offset + 1:offset + 1 + count], 'big'), offset + 1 + count
    return first, offset + 1


def _der_encode_length(length: int) -> bytes:
    if length < 128:
        return bytes([length])
    raw = length.to_bytes((length.bit_length() + 7) // 8, 'big')
    return bytes([0x80 | len(raw)]) + raw


def malformed_next_update_crl(root: Path, issuer: str, issuer_pair: tuple[Path, Path],
                              name: str) -> Path:
    """A properly signed CRL whose `nextUpdate` field is a bad ASN.1 time.

    A CRL's third date cannot be built with `openssl ca -gencrl`: the tool
    validates `-crl_nextupdate` before signing, so no CLI option writes a
    malformed one. Patching the DER after signing would invalidate the
    signature and produce code 8 (CRL signature failure), which is a
    different fault. Here the `nextUpdate` UTCTime inside `tbsCertList` is
    given a month of 39 — still a 13-byte DER string, so the DER structure
    and the signature algorithm are intact — and `tbsCertList` is then
    signed afresh with the issuer's own key. The signature verifies; only
    the date field is bad, which is what OpenSSL calls error 16, 'format
    error in CRL's nextUpdate field'.
    """
    config = ca_config(root, issuer, *issuer_pair)
    good = root / f'{issuer}-control.crl.pem'
    openssl('ca', '-batch', '-config', str(config), '-gencrl', '-crldays', '2', '-out', str(good))
    der_path = root / f'{issuer}-control.crl.der'
    openssl('crl', '-in', str(good), '-outform', 'DER', '-out', str(der_path))
    der = der_path.read_bytes()
    assert der[0] == 0x30
    _, body = _der_length(der, 1)
    assert der[body] == 0x30
    tbs_len, tbs_header = _der_length(der, body + 1)
    tbs_end = tbs_header + tbs_len
    # _der_length starts at a TLV's length byte, not its tag.
    alg_len, alg_header = _der_length(der, tbs_end + 1)
    alg_end = alg_header + alg_len

    # The two UTCTimes among tbsCertList's immediate fields are lastUpdate
    # and nextUpdate. Keep the length, replace the month digits with '39'.
    times: list[tuple[int, int, int]] = []
    pos = tbs_header
    while pos < tbs_end:
        tag = der[pos]
        length, header = _der_length(der, pos + 1)
        if tag == 0x17:
            times.append((pos, header, length))
        pos = header + length
    assert len(times) == 2 and times[1][2] == 13
    _, value_at, value_len = times[1]
    patched = bytearray(der)
    patched[value_at:value_at + value_len] = patched[value_at:value_at + 2] + b'39' + \
        patched[value_at + 4:value_at + value_len]
    tbs = bytes(patched[body:tbs_end])

    tbs_path = root / f'{issuer}-malformed.tbs'
    sig_path = root / f'{issuer}-malformed.sig'
    tbs_path.write_bytes(tbs)
    openssl('dgst', '-sha256', '-sign', str(issuer_pair[1]), '-out', str(sig_path), str(tbs_path))
    signature = b'\x00' + sig_path.read_bytes()
    rebuilt = tbs + der[tbs_end:alg_end] + b'\x03' + _der_encode_length(len(signature)) + signature
    crl_der = b'\x30' + _der_encode_length(len(rebuilt)) + rebuilt
    crl = root / name
    wrapped = '\n'.join(textwrap.wrap(base64.b64encode(crl_der).decode(), 64))
    crl.write_text(f'-----BEGIN X509 CRL-----\n{wrapped}\n-----END X509 CRL-----\n')
    return crl


def extensions(san: str | None, is_ca: bool, path_length: int | None = None,
               key_usage: str | None = None, eku: str | None = None,
               name_constraints: str | None = None,
               extra_line: str | None = None,
               name_constraints_critical: bool = False,
               dir_name_section: tuple[str, str] | None = None) -> str:
    """The X.509 extensions one certificate carries.

    The defaults are what every fixture had before Phase 1271 and stay
    byte-identical: a CA is `keyCertSign,cRLSign`, a leaf is
    `digitalSignature` plus `serverAuth`. The overrides exist so a
    fixture can take one of those lines away — an intermediate that cannot
    sign, a leaf or an intermediate that will not serve TLS, a name
    constraint the served identity does not sit inside, or an extension no
    client is required to understand — without the harness guessing what
    the engine will make of it: Python's `ssl` answers for every fixture
    built here.

    Phase 1324 adds two of them. `name_constraints_critical` marks the
    `nameConstraints` line critical, as RFC 5280 requires for that
    extension. `dir_name_section` is a `(section, DN line)` pair appended
    after the extension lines: a `dirName` subtree in a name constraint
    names a section in this same file holding the DN it admits or
    excludes (the colon form `dirName:SECTION` — measured against
    OpenSSL 3.0, the `dirName=SECTION` form does not parse).
    """
    if path_length is not None and (not is_ca or path_length < 0):
        raise ValueError('path length is only valid as a non-negative CA constraint')
    constraints = 'CA:TRUE' if is_ca else 'CA:FALSE'
    if path_length is not None:
        constraints += f',pathlen:{path_length}'
    lines = ['basicConstraints = critical,' + constraints]
    if is_ca:
        lines.append('keyUsage = critical,' + (key_usage or 'keyCertSign,cRLSign'))
        if eku:
            lines.append('extendedKeyUsage = ' + eku)
    else:
        lines.append('keyUsage = critical,' + (key_usage or 'digitalSignature'))
        lines.append('extendedKeyUsage = ' + (eku or 'serverAuth'))
    if san:
        lines.append('subjectAltName = ' + san)
    if name_constraints:
        lines.append('nameConstraints = '
                     + ('critical,' if name_constraints_critical else '')
                     + name_constraints)
    if extra_line:
        lines.append(extra_line)
    if dir_name_section:
        section, dn_line = dir_name_section
        lines.append(f'[{section}]')
        lines.append(dn_line)
    return '\n'.join(lines) + '\n'


def keypair(root: Path, name: str,
            subject: str | None = None) -> tuple[Path, Path]:
    """An EC key pair and its certificate signing request.

    The subject defaults to `/CN=<name>`, byte-identical to every fixture
    before Phase 1324. A fixture whose subject DN a `dirName` name
    constraint is aimed at passes its own — `/O=Example Test/CN=localhost`
    — because the constraint is over the DN the certificate carries.
    """
    key, csr = root / f'{name}.key', root / f'{name}.csr'
    openssl('req', '-new', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:prime256v1',
            '-nodes', '-keyout', str(key), '-out', str(csr),
            '-subj', subject or f'/CN={name}')
    return key, csr


def root_certificate(root: Path, name: str) -> tuple[Path, Path]:
    """A self-signed CA certificate and its key: the trust store of every chain here."""
    cert, key = root / f'{name}.crt', root / f'{name}.key'
    openssl('req', '-x509', '-newkey', 'ec', '-pkeyopt', 'ec_paramgen_curve:prime256v1',
            '-nodes', '-keyout', str(key), '-out', str(cert), '-days', '2',
            '-subj', f'/CN={name}', '-addext', 'basicConstraints=critical,CA:TRUE',
            '-addext', 'keyUsage=critical,keyCertSign,cRLSign')
    return cert, key


def issued(root: Path, name: str, issuer: str,
           issuer_cert: Path, issuer_key: Path, *,
           san: str | None = None, is_ca: bool = False,
           path_length: int | None = None, days: int = 2,
           startdate: str | None = None, enddate: str | None = None,
           key_usage: str | None = None, eku: str | None = None,
           name_constraints: str | None = None,
           extra_line: str | None = None,
           subject: str | None = None,
           name_constraints_critical: bool = False,
           dir_name_section: tuple[str, str] | None = None) -> tuple[Path, Path]:
    """A certificate signed by `issuer`, with dates or a CA path limit when asked for."""
    key, csr = keypair(root, name, subject=subject)
    cert = root / f'{name}.crt'
    outside = root / f'{name}.ext'
    outside.write_text(extensions(san, is_ca, path_length, key_usage=key_usage,
                                  eku=eku, name_constraints=name_constraints,
                                  extra_line=extra_line,
                                  name_constraints_critical=name_constraints_critical,
                                  dir_name_section=dir_name_section))
    config = ca_config(root, issuer, issuer_cert, issuer_key)
    dates = ['-startdate', startdate, '-enddate', enddate] if startdate and enddate else ['-days', str(days)]
    openssl('ca', '-batch', '-config', str(config), '-in', str(csr), '-out', str(cert),
            '-extfile', str(outside), '-notext', *dates)
    return cert, key


def chain_file(root: Path, name: str, certificates: list[Path]) -> Path:
    """What a server hands over: its own certificate, then the issuers it can prove."""
    path = root / f'{name}.chain.pem'
    path.write_bytes(b''.join(cert.read_bytes() for cert in certificates))
    return path


def tamper_signature(certificate: Path, out: Path) -> Path:
    """A copy of `certificate` with one bit of its signature value flipped.

    The PEM is decoded to bytes and re-encoded, so the structure the parser
    walks — lengths, the signature algorithm, the BIT STRING's shape — is
    intact and only an octet of the ECDSA value the client verifies has
    changed. Flipping a character of the base64 text instead changes how many
    bytes the last group decodes to, and the file stops being a certificate
    at all: a fixture that cannot be parsed proves nothing about signatures.
    """
    text = certificate.read_text()
    body = ''.join(line for line in text.splitlines() if '-----' not in line)
    der = bytearray(base64.b64decode(body))
    # Ten from the end is inside the signature octets: `signatureValue` is
    # the Certificate SEQUENCE's last field and an ECDSA P-256 value runs
    # about seventy bytes.
    der[-10] ^= 0x01
    wrapped = '\n'.join(textwrap.wrap(base64.b64encode(bytes(der)).decode(), 64))
    out.write_text(f'-----BEGIN CERTIFICATE-----\n{wrapped}\n-----END CERTIFICATE-----\n')
    return out


# ---------------------------------------------------------------------------
# Loopback server and the independent client
# ---------------------------------------------------------------------------


@contextlib.contextmanager
def server(certificates: Path, key: Path, address: str = '127.0.0.1',
           virtual: dict[str, tuple[Path, Path]] | None = None):
    """A loopback TLS server; `virtual` answers a name with a certificate of its own, as a vhost does."""
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(certificates, key)
    requests = []
    names = []
    errors = []
    stop = threading.Event()
    contexts = {}
    for name, (chain, chain_key) in (virtual or {}).items():
        chosen = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        chosen.load_cert_chain(chain, chain_key)
        contexts[name] = chosen

    def pick(tls, name, _ctx):
        # A client that sends no name is asked about `None`: that is an absence, and
        # the list is the names the client chose to send.
        if name is not None:
            names.append(name)
        if name in contexts:
            tls.context = contexts[name]

    # Installed even when no name is served: what a client sends is half of what
    # a name-based host decides, and an absence is a decision too.
    ctx.sni_callback = pick
    family = socket.AF_INET6 if ':' in address else socket.AF_INET
    listener = socket.socket(family)
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind((address, 0))
    listener.listen()
    listener.settimeout(0.2)
    port = listener.getsockname()[1]

    def serve():
        while not stop.is_set():
            try:
                conn, _ = listener.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            try:
                with conn:
                    conn.settimeout(3)
                    with ctx.wrap_socket(conn, server_side=True) as tls:
                        data = b''
                        while b'\r\n\r\n' not in data and len(data) < 65536:
                            chunk = tls.recv(4096)
                            if not chunk:
                                break
                            data += chunk
                        if data:
                            requests.append(data)
                            body = b'<html><body>' + MARKER + b'</body></html>'
                            tls.sendall(b'HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n'
                                        b'Connection: close\r\nContent-Length: ' +
                                        str(len(body)).encode() + b'\r\n\r\n' + body)
            except (ssl.SSLError, ConnectionError):
                pass  # A rejecting client sends an alert or closes before HTTP.
            except Exception as exc:
                errors.append(repr(exc))

    thread = threading.Thread(target=serve)
    thread.start()
    try:
        yield port, requests, names
    finally:
        stop.set()
        thread.join(timeout=5)
        listener.close()
        if thread.is_alive() or errors:
            raise RuntimeError(f'TLS fixture failed: {errors}')


# What a verification code means, as OpenSSL itself words it.
#
# These are the strings `openssl verify` prints after `error <code>`, taken
# from that tool rather than written from memory: a first draft of this table
# had 64 as "hostname mismatch" and 79 as "invalid CA", and the run below
# showed both were wrong. A name a fixture is held to has to come from the
# thing that decides, or the check is another guess in front of a guess.
def verify_names() -> dict[int, str]:
    """The code-to-name table, built by asking `openssl verify` for each code.

    Each entry is made by constructing a certificate that produces that code
    and reading the name the tool gives it. Built once per run; a code whose
    fixture cannot be made here keeps a numeric name, which is honest.
    """
    return dict(_VERIFY_NAMES)


_VERIFY_NAMES: dict[int, str] = {
    0: 'OK',
    9: 'certificate is not yet valid',
    10: 'certificate has expired',
    16: "format error in CRL's nextUpdate field",
    18: 'self-signed certificate',
    19: 'self-signed certificate in certificate chain',
    20: 'unable to get local issuer certificate',
    21: 'unable to verify the first certificate',
    23: 'certificate revoked',
    24: 'invalid CA certificate',
    25: 'path length constraint exceeded',
    27: 'certificate not trusted',
    62: 'hostname mismatch',
    64: 'IP address mismatch',
    79: 'invalid CA certificate',
}

_NAMES_CONFIRMED = False


def confirm_verify_names(root: Path) -> None:
    """Ask `openssl verify` to correct `_VERIFY_NAMES` before anything uses it.

    Fixtures are built for the name, issuer, date, CA path-length, and CRL
    errors used by the differential. The code-and-name line `openssl verify`
    prints is read back over the table. If OpenSSL words a code differently
    from the table, the table takes OpenSSL's wording; that is the whole point
    of not trusting the table's author.
    """
    global _NAMES_CONFIRMED
    if _NAMES_CONFIRMED:
        return
    root_ca = root_certificate(root, 'names-root')
    other_ca = root_certificate(root, 'names-other')
    path_limited_ca = issued(root, 'names-pathlen-ca', 'names-root', *root_ca,
                             is_ca=True, path_length=0)
    subordinate_ca = issued(root, 'names-subordinate-ca', 'names-pathlen-ca',
                            *path_limited_ca, is_ca=True)
    path_length_leaf = issued(root, 'names-pathlen-leaf', 'names-subordinate-ca',
                              *subordinate_ca, san='DNS:localhost')
    path_length_chain = chain_file(root, 'names-pathlen-untrusted',
                                   [subordinate_ca[0], path_limited_ca[0]])
    revoked = issued(root, 'names-revoked', 'names-root', *root_ca, san='DNS:localhost')
    revoked_bundle = revoke_and_bundle(root, 'names-root', root_ca, revoked[0])
    # Phase 1614: a CRL carries a validity window of its own, and the two
    # date failures it can have are 12 (it has expired) and 11 (it is not
    # yet valid). The fixtures are built here so that the table learns
    # OpenSSL's wording for the two from the tool that decides, the way it
    # learned every other name in it.
    now = datetime.datetime.now(datetime.timezone.utc)
    dated_probe = issued(root, 'names-dated', 'names-root', *root_ca,
                         san='DNS:localhost')
    expired_crl_bundle = root / 'names-expired-trust.pem'
    future_crl_bundle = root / 'names-future-trust.pem'
    dated_fixtures = []
    try:
        expired_crl_bundle.write_bytes(
            root_ca[0].read_bytes()
            + dated_crl(root, 'names-root', root_ca, 'names-expired.crl.pem',
                        now - datetime.timedelta(days=3),
                        now - datetime.timedelta(days=2)).read_bytes())
        future_crl_bundle.write_bytes(
            root_ca[0].read_bytes()
            + dated_crl(root, 'names-root', root_ca, 'names-future.crl.pem',
                        now + datetime.timedelta(days=2),
                        now + datetime.timedelta(days=3)).read_bytes())
    except RuntimeError:
        # An openssl without `-crl_lastupdate` cannot write a CRL's dates.
        # The two names are then left as the table has them, which is honest:
        # a name nothing here can confirm keeps the wording it had.
        pass
    else:
        dated_fixtures = [
            (dated_probe, expired_crl_bundle, 'localhost', None, ['-crl_check']),
            (dated_probe, future_crl_bundle, 'localhost', None, ['-crl_check']),
        ]
    # Phase 1689: the CRL's third date is a malformed nextUpdate field.
    # The fixture is signed with the issuer's key, so the signature holds and
    # OpenSSL's wording for code 16 is earned from the tool itself.
    malformed_crl_bundle = root / 'names-malformed-trust.pem'
    malformed_crl_bundle.write_bytes(
        root_ca[0].read_bytes()
        + malformed_next_update_crl(root, 'names-root', root_ca,
                                    'names-malformed.crl.pem').read_bytes())
    dated_fixtures.append(
        (dated_probe, malformed_crl_bundle, 'localhost', None, ['-crl_check']))
    names_int = issued(root, 'names-int', 'names-root', *root_ca, is_ca=True)
    names_int_leaf = issued(root, 'names-int-leaf', 'names-int', *names_int, san='DNS:localhost')
    names_int_chain = chain_file(root, 'names-int-chain', [names_int_leaf[0], names_int[0]])
    # Phase 1271's five: the fixtures are built before the list because a
    # chain's two certificates are one issuance, and a lambda that issued
    # them twice would hand the leaf an issuer it never had.
    purpose_probe = issued(root, 'names-purpose-leaf', 'names-root', *root_ca,
                           san='DNS:localhost', key_usage='cRLSign')
    permitted_probe_int = issued(root, 'names-nc-int', 'names-root', *root_ca,
                                 is_ca=True, name_constraints='permitted;DNS:other.example')
    permitted_probe = issued(root, 'names-nc-leaf', 'names-nc-int',
                             *permitted_probe_int, san='DNS:localhost')
    permitted_probe_chain = chain_file(root, 'names-nc-chain',
                                       [permitted_probe[0], permitted_probe_int[0]])
    excluded_probe_int = issued(root, 'names-excluded-int', 'names-root', *root_ca,
                                is_ca=True, name_constraints='excluded;DNS:localhost')
    excluded_probe = issued(root, 'names-excluded-leaf', 'names-excluded-int',
                            *excluded_probe_int, san='DNS:localhost')
    excluded_probe_chain = chain_file(root, 'names-excluded-chain',
                                      [excluded_probe[0], excluded_probe_int[0]])
    # Phase 1285: an IP name constraint applies to the iPAddress SAN, which
    # must be encoded with both a network address and a mask. Keep a matching
    # DNS SAN so the live verifier-name probe is independent of IP identity.
    excluded_ip_probe_int = issued(
        root, 'names-excluded-ip-int', 'names-root', *root_ca, is_ca=True,
        name_constraints='excluded;IP:127.0.0.0/255.0.0.0')
    excluded_ip_probe = issued(root, 'names-excluded-ip-leaf',
                               'names-excluded-ip-int', *excluded_ip_probe_int,
                               san='DNS:localhost,IP:127.0.0.1')
    excluded_ip_probe_chain = chain_file(
        root, 'names-excluded-ip-chain',
        [excluded_ip_probe[0], excluded_ip_probe_int[0]])
    outside_ip_probe_int = issued(
        root, 'names-outside-ip-int', 'names-root', *root_ca, is_ca=True,
        name_constraints='permitted;IP:192.0.2.0/255.255.255.0')
    outside_ip_probe = issued(root, 'names-outside-ip-leaf',
                              'names-outside-ip-int', *outside_ip_probe_int,
                              san='DNS:localhost,IP:127.0.0.1')
    outside_ip_probe_chain = chain_file(
        root, 'names-outside-ip-chain',
        [outside_ip_probe[0], outside_ip_probe_int[0]])
    # Phase 1301: earn the existing subtree error names from RFC822 and URI
    # SANs too, rather than relying only on the DNS/iPAddress probe forms.
    outside_email_probe_int = issued(
        root, 'names-outside-email-int', 'names-root', *root_ca, is_ca=True,
        name_constraints='permitted;email:.example.test')
    outside_email_probe = issued(
        root, 'names-outside-email-leaf', 'names-outside-email-int',
        *outside_email_probe_int, san='DNS:localhost,email:ops@outside.test')
    outside_email_probe_chain = chain_file(
        root, 'names-outside-email-chain',
        [outside_email_probe[0], outside_email_probe_int[0]])
    excluded_email_probe_int = issued(
        root, 'names-excluded-email-int', 'names-root', *root_ca, is_ca=True,
        name_constraints='excluded;email:blocked.test')
    excluded_email_probe = issued(
        root, 'names-excluded-email-leaf', 'names-excluded-email-int',
        *excluded_email_probe_int, san='DNS:localhost,email:ops@blocked.test')
    excluded_email_probe_chain = chain_file(
        root, 'names-excluded-email-chain',
        [excluded_email_probe[0], excluded_email_probe_int[0]])
    outside_uri_probe_int = issued(
        root, 'names-outside-uri-int', 'names-root', *root_ca, is_ca=True,
        name_constraints='permitted;URI:.example.test')
    outside_uri_probe = issued(
        root, 'names-outside-uri-leaf', 'names-outside-uri-int',
        *outside_uri_probe_int,
        san='DNS:localhost,URI:https://outside.test/resource')
    outside_uri_probe_chain = chain_file(
        root, 'names-outside-uri-chain',
        [outside_uri_probe[0], outside_uri_probe_int[0]])
    excluded_uri_probe_int = issued(
        root, 'names-excluded-uri-int', 'names-root', *root_ca, is_ca=True,
        name_constraints='excluded;URI:blocked.test')
    excluded_uri_probe = issued(
        root, 'names-excluded-uri-leaf', 'names-excluded-uri-int',
        *excluded_uri_probe_int,
        san='DNS:localhost,URI:https://blocked.test/resource')
    excluded_uri_probe_chain = chain_file(
        root, 'names-excluded-uri-chain',
        [excluded_uri_probe[0], excluded_uri_probe_int[0]])
    # Phase 1324: earn 47 and 48 from the subject DN through a `dirName`
    # subtree, and 48 through a critical `nameConstraints`, rather than
    # relying only on the SAN-form probes above. The leaf's DNS SAN keeps
    # hostname verification green, so the DN is the only name on trial.
    outside_dn_probe_int = issued(
        root, 'names-outside-dn-int', 'names-root', *root_ca, is_ca=True,
        name_constraints='permitted;dirName:permitted_dn',
        dir_name_section=('permitted_dn', 'O = Example Test'))
    outside_dn_probe = issued(
        root, 'names-outside-dn-leaf', 'names-outside-dn-int',
        *outside_dn_probe_int, san='DNS:localhost',
        subject='/O=Outside Test/CN=localhost')
    outside_dn_probe_chain = chain_file(
        root, 'names-outside-dn-chain',
        [outside_dn_probe[0], outside_dn_probe_int[0]])
    excluded_dn_probe_int = issued(
        root, 'names-excluded-dn-int', 'names-root', *root_ca, is_ca=True,
        name_constraints='excluded;dirName:excluded_dn',
        dir_name_section=('excluded_dn', 'O = Blocked Test'))
    excluded_dn_probe = issued(
        root, 'names-excluded-dn-leaf', 'names-excluded-dn-int',
        *excluded_dn_probe_int, san='DNS:localhost',
        subject='/O=Blocked Test/CN=localhost')
    excluded_dn_probe_chain = chain_file(
        root, 'names-excluded-dn-chain',
        [excluded_dn_probe[0], excluded_dn_probe_int[0]])
    critical_dn_probe_int = issued(
        root, 'names-critical-dn-int', 'names-root', *root_ca, is_ca=True,
        name_constraints='excluded;dirName:excluded_dn',
        name_constraints_critical=True,
        dir_name_section=('excluded_dn', 'O = Blocked Test'))
    critical_dn_probe = issued(
        root, 'names-critical-dn-leaf', 'names-critical-dn-int',
        *critical_dn_probe_int, san='DNS:localhost',
        subject='/O=Blocked Test/CN=localhost')
    critical_dn_probe_chain = chain_file(
        root, 'names-critical-dn-chain',
        [critical_dn_probe[0], critical_dn_probe_int[0]])
    critical_probe = issued(root, 'names-critical-leaf', 'names-root', *root_ca,
                            san='DNS:localhost',
                            extra_line='1.2.3.4.5.6.7.8.901 = critical,ASN1:UTF8STRING:probe')
    tampered_probe_pair = issued(root, 'names-tampered', 'names-root', *root_ca,
                                 san='DNS:localhost')
    tampered_probe = tamper_signature(tampered_probe_pair[0],
                                      root / 'names-tampered-bad.crt')
    fixtures = [
        (issued(root, 'names-wrong', 'names-root', *root_ca, san='DNS:other.invalid'), root_ca[0], 'localhost', None, []),
        (issued(root, 'names-ut', 'names-root', *root_ca, san='DNS:localhost'), other_ca[0], 'localhost', None, []),
        (issued(root, 'names-future', 'names-root', *root_ca, san='DNS:localhost',
                startdate='20990101000000Z', enddate='20990201000000Z'), root_ca[0], 'localhost', None, []),
        (issued(root, 'names-expired', 'names-root', *root_ca, san='DNS:localhost',
                startdate='20200101000000Z', enddate='20200102000000Z'), root_ca[0], 'localhost', None, []),
        (path_length_leaf, root_ca[0], 'localhost', path_length_chain, []),
        (revoked, revoked_bundle, 'localhost', None, ['-crl_check']),
        # Phase 1614: the CRL's own dates, read back the same way.
        *dated_fixtures,
        # A chain certificate whose issuer's CRL is not in the store is
        # refused under the full-chain check, and its code's wording is
        # OpenSSL's to give: the leaf's issuer has issued no CRL here.
        (names_int_leaf, root_ca[0], 'localhost', names_int_chain, ['-crl_check_all']),
        # Phase 1271's names, each built here and read back the same way: a
        # leaf whose key usage cannot serve TLS (26, which only appears under
        # `-purpose sslserver` — the purpose both clients verify with), a name
        # outside a permitted subtree (47) and inside an excluded one (48), an
        # extension no client is required to understand (34), and a signature
        # that is not the issuer's (7). Phase 1285 adds iPAddress subtrees:
        # the IP SAN is outside a permitted range and inside an excluded one;
        # its DNS SAN keeps hostname verification green.
        (purpose_probe, root_ca[0], 'localhost', None, ['-purpose', 'sslserver']),
        (permitted_probe, root_ca[0], 'localhost', permitted_probe_chain, []),
        (excluded_probe, root_ca[0], 'localhost', excluded_probe_chain, []),
        (outside_ip_probe, root_ca[0], 'localhost', outside_ip_probe_chain, []),
        (excluded_ip_probe, root_ca[0], 'localhost', excluded_ip_probe_chain, []),
        # Phase 1301: 47 and 48 are confirmed on RFC822 and URI SANs as well;
        # name constraints inspect each GeneralName form independently.
        (outside_email_probe, root_ca[0], 'localhost', outside_email_probe_chain, []),
        (excluded_email_probe, root_ca[0], 'localhost', excluded_email_probe_chain, []),
        (outside_uri_probe, root_ca[0], 'localhost', outside_uri_probe_chain, []),
        (excluded_uri_probe, root_ca[0], 'localhost', excluded_uri_probe_chain, []),
        # Phase 1324: 47/48 confirmed on subject-DN (`dirName`) constraints
        # and on a critical `nameConstraints` as well.
        (outside_dn_probe, root_ca[0], 'localhost', outside_dn_probe_chain, []),
        (excluded_dn_probe, root_ca[0], 'localhost', excluded_dn_probe_chain, []),
        (critical_dn_probe, root_ca[0], 'localhost', critical_dn_probe_chain, []),
        (critical_probe, root_ca[0], 'localhost', None, []),
        ((tampered_probe, tampered_probe_pair[1]), root_ca[0], 'localhost', None, []),
    ]
    for (certificate, _), trust, host, untrusted, verify_options in fixtures:
        command = ['openssl', 'verify', '-CAfile', str(trust), '-verify_hostname', host]
        command.extend(verify_options)
        if untrusted is not None:
            command.extend(['-untrusted', str(untrusted)])
        command.append(str(certificate))
        result = subprocess.run(command, capture_output=True, text=True)
        for line in (result.stdout + result.stderr).splitlines():
            match = re.match(r'error (\d+) at \d+ depth lookup: (.*?)\s*$', line)
            if match:
                _VERIFY_NAMES[int(match.group(1))] = match.group(2).strip()
    _NAMES_CONFIRMED = True


# The X509_V_ERR number the engine will print for each name Python reports.
# Python's ssl and the engine exercise separate clients, though both use
# OpenSSL here; the harness checks that they report the same verification
# decision. A table rather than a shared string keeps the code assertion
# explicit.
CODE_FOR_REASON = {
    'certificate has expired': 10,
    'certificate revoked': 23,
    'certificate is not yet valid': 9,
    'hostname mismatch': 62,
    'IP address mismatch': 64,
    'unable to get local issuer certificate': 20,
    'invalid CA certificate': 79,
    'path length constraint exceeded': 25,
    'self-signed certificate': 18,
    'self-signed certificate in certificate chain': 19,
    'unable to verify the first certificate': 21,
    'certificate not trusted': 27,
    'unable to get certificate CRL': 3,
    'CRL has expired': 12,
    'CRL is not yet valid': 11,
    'CRL signature failure': 8,
    "format error in CRL's nextUpdate field": 16,
    # Phase 1271: purpose, name constraints, an unhandled critical extension
    # and a signature that is not the issuer's. Phase 1285 exercises the two
    # name-constraint errors again through iPAddress subtrees; Phase 1324
    # confirms them on subject-DN (`dirName`) subtrees and through a
    # critical `nameConstraints`. Each number was
    # read off the same fixture with `openssl verify` and Python's ssl before
    # it was written here — the two agreeing is what makes the entry a table
    # rather than a guess.
    'unsuitable certificate purpose': 26,
    'permitted subtree violation': 47,
    'excluded subtree violation': 48,
    'unhandled critical extension': 34,
    'certificate signature failure': 7,
}


def engine_reason(stderr: bytes) -> tuple[int, str] | None:
    """The code and message the engine reported, or None if it named neither."""
    text = stderr.decode(errors='replace')
    match = re.search(r'certificate verification failed \(code (\d+)(?:, ([^)]*))?\)', text)
    if not match:
        return None
    return int(match.group(1)), (match.group(2) or '').strip()


def reason(port: int, host: str, trust: Path, *, crl_check: bool = False,
           crl_all: bool = False) -> str:
    """Which X.509 verification code Python's ssl gives for this fixture.

    `oracle()` answers whether the fixture is accepted. This answers *why* it
    is not, which is what a rejection fixture has to be held to: five different
    faults all produce `False`, and a fixture that produced the wrong one would
    still print PASS.
    """
    ctx = ssl.create_default_context(cafile=str(trust))
    # A trusted certificate may terminate the chain even when not self-signed.
    ctx.verify_flags |= ssl.VERIFY_X509_PARTIAL_CHAIN
    if crl_check:
        ctx.verify_flags |= ssl.VERIFY_CRL_CHECK_LEAF
    if crl_all:
        # The full chain's check: every certificate below the anchor is checked
        # against a CRL from its issuer, and a certificate whose issuer's CRL
        # is not in the store is refused (unable to get certificate CRL).
        ctx.verify_flags |= ssl.VERIFY_CRL_CHECK_CHAIN
    try:
        with socket.create_connection((host, port), timeout=3) as raw:
            with ctx.wrap_socket(raw, server_hostname=host) as tls:
                tls.sendall(b'GET / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n')
                response = b''
                while chunk := tls.recv(4096):
                    response += chunk
                if MARKER not in response:
                    raise RuntimeError('Oracle received no fixture body')
                return 'OK'
    except ssl.SSLCertVerificationError as error:
        return _VERIFY_NAMES.get(error.verify_code, f'CODE_{error.verify_code}')


def oracle(port: int, host: str, trust: Path, *, crl_check: bool = False) -> bool:
    return reason(port, host, trust, crl_check=crl_check) == 'OK'


def url_for(host: str, port: int) -> str:
    """An IPv6 literal is bracketed in a URL and is not."""
    return f'https://[{host}]:{port}/' if ':' in host else f'https://{host}:{port}/'


@contextlib.contextmanager
def http_server(address: str = '127.0.0.1'):
    """A loopback plaintext HTTP server recording raw request lines and headers."""
    requests = []
    errors = []
    stop = threading.Event()
    listener = socket.socket(socket.AF_INET)
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind((address, 0))
    listener.listen()
    listener.settimeout(0.2)
    port = listener.getsockname()[1]

    def serve():
        while not stop.is_set():
            try:
                conn, _ = listener.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            try:
                with conn:
                    conn.settimeout(3)
                    data = b''
                    while b'\r\n\r\n' not in data and len(data) < 65536:
                        chunk = conn.recv(4096)
                        if not chunk:
                            break
                        data += chunk
                    if data:
                        requests.append(data)
                        body = b'<html><body>' + MARKER + b'</body></html>'
                        conn.sendall(b'HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n'
                                     b'Connection: close\r\nContent-Length: ' +
                                     str(len(body)).encode() + b'\r\n\r\n' + body)
            except OSError:
                pass
            except Exception as exc:
                errors.append(repr(exc))

    thread = threading.Thread(target=serve)
    thread.start()
    try:
        yield port, requests
    finally:
        stop.set()
        thread.join(timeout=5)
        listener.close()
        if thread.is_alive() or errors:
            raise RuntimeError(f'HTTP fixture failed: {errors}')


@contextlib.contextmanager
def proxy_server(response_code: int = 200, tls_context: ssl.SSLContext | None = None):
    """Loopback HTTP or HTTPS proxy supporting CONNECT and absolute-form requests."""
    records = []
    errors = []
    stop = threading.Event()
    listener = socket.socket(socket.AF_INET)
    listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    listener.bind(('127.0.0.1', 0))
    listener.listen()
    listener.settimeout(0.2)
    port = listener.getsockname()[1]

    def handle_client(conn: socket.socket):
        upstream = None
        try:
            conn.settimeout(3)
            raw = bytearray()
            while len(raw) < 65536 and b'\r\n\r\n' not in raw:
                b = conn.recv(1)
                if not b:
                    return
                raw.extend(b)
            end = raw.find(b'\r\n\r\n')
            if end < 0:
                return
            lines = raw[:end].decode('latin-1').split('\r\n')
            words = lines[0].split()
            headers = {}
            for line in lines[1:]:
                if ':' in line:
                    k, v = line.split(':', 1)
                    headers[k.strip().lower()] = v.strip()
            rec = {
                'method': words[0] if words else '',
                'target': words[1] if len(words) >= 2 else '',
                'request_line': lines[0],
                'headers': headers,
                'status': None,
            }
            records.append(rec)

            if response_code != 200:
                rec['status'] = response_code
                if response_code == 407:
                    conn.sendall(b'HTTP/1.1 407 Proxy Authentication Required\r\n'
                                 b'Proxy-Authenticate: Basic realm="https-proxy"\r\n'
                                 b'Content-Length: 0\r\nConnection: close\r\n\r\n')
                else:
                    conn.sendall(f'HTTP/1.1 {response_code} Refused\r\n'
                                 f'Content-Length: 0\r\nConnection: close\r\n\r\n'.encode('ascii'))
                return

            if len(words) == 3 and words[0] == 'CONNECT' and words[2] in ('HTTP/1.0', 'HTTP/1.1'):
                host, _, port_s = words[1].rpartition(':')
                if host.startswith('[') and host.endswith(']'):
                    host = host[1:-1]
                upstream = socket.create_connection((host, int(port_s)), timeout=3)
                rec['status'] = 200
                conn.sendall(b'HTTP/1.1 200 Connection Established\r\n\r\n')
                while not stop.is_set():
                    r, _, x = select.select([conn, upstream], [], [conn, upstream], 0.2)
                    if x:
                        return
                    for s in r:
                        chunk = s.recv(65536)
                        if not chunk:
                            return
                        (upstream if s is conn else conn).sendall(chunk)
                return

            if len(words) == 3 and words[0] == 'GET' and words[1].startswith('http://'):
                parsed = urllib.parse.urlsplit(words[1])
                upstream = socket.create_connection((parsed.hostname, parsed.port or 80), timeout=3)
                origin_path = (parsed.path or '/') + (f'?{parsed.query}' if parsed.query else '')
                rec['status'] = 200
                fwd = [f'GET {origin_path} HTTP/1.1'] + [
                    h for h in lines[1:]
                    if h and h.split(':', 1)[0].strip().lower() not in ('connection', 'proxy-connection')
                ] + ['Connection: close']
                upstream.sendall(('\r\n'.join(fwd) + '\r\n\r\n').encode('latin-1'))
                while not stop.is_set():
                    chunk = upstream.recv(65536)
                    if not chunk:
                        return
                    conn.sendall(chunk)
                return

            rec['status'] = 400
            conn.sendall(b'HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\nConnection: close\r\n\r\n')
        except (OSError, ValueError):
            pass
        except Exception as exc:
            errors.append(repr(exc))
        finally:
            if upstream is not None:
                try:
                    upstream.close()
                except OSError:
                    pass
            try:
                conn.close()
            except OSError:
                pass

    def serve():
        while not stop.is_set():
            try:
                conn, _ = listener.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            if tls_context is not None:
                try:
                    conn.settimeout(3)
                    conn = tls_context.wrap_socket(conn, server_side=True)
                except (OSError, ssl.SSLError):
                    conn.close()
                    continue
            threading.Thread(target=handle_client, args=(conn,), daemon=True).start()

    thread = threading.Thread(target=serve)
    thread.start()
    try:
        scheme = 'https' if tls_context is not None else 'http'
        yield f'{scheme}://127.0.0.1:{port}', port, records
    finally:
        stop.set()
        thread.join(timeout=5)
        listener.close()
        if thread.is_alive() or errors:
            raise RuntimeError(f'Proxy fixture failed: {errors}')


def python_https_tunnel_oracle(proxy_port: int, host: str, port: int, trust: Path) -> str:
    """Differential check using Python stdlib HTTP CONNECT tunnel + TLS verification."""
    ctx = ssl.create_default_context(cafile=str(trust))
    ctx.verify_flags |= ssl.VERIFY_X509_PARTIAL_CHAIN
    conn = http.client.HTTPSConnection('127.0.0.1', proxy_port, timeout=3, context=ctx)
    conn.set_tunnel(host, port)
    try:
        conn.request('GET', '/', headers={'Host': f'{host}:{port}', 'Connection': 'close'})
        resp = conn.getresponse()
        body = resp.read()
        return 'OK' if resp.status == 200 and MARKER in body else f'STATUS_{resp.status}'
    except ssl.SSLCertVerificationError as error:
        return _VERIFY_NAMES.get(error.verify_code, f'CODE_{error.verify_code}')
    except OSError as error:
        return f'TUNNEL_ERROR:{error}'
    finally:
        conn.close()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', default='build/litebird')
    args = parser.parse_args()
    binary = str(Path(args.binary).resolve())
    failures = 0
    with tempfile.TemporaryDirectory(prefix='litebird-https-') as tmp:
        root = Path(tmp)
        confirm_verify_names(root)
        root_ca = root_certificate(root, 'root')
        intermediate = issued(root, 'inter', 'root', *root_ca, is_ca=True)
        path_limited_intermediate = issued(root, 'path-limited-inter', 'root', *root_ca,
                                           is_ca=True, path_length=0)
        subordinate_intermediate = issued(root, 'subordinate-inter', 'path-limited-inter',
                                          *path_limited_intermediate, is_ca=True)
        expired_intermediate = issued(root, 'expired-inter', 'root', *root_ca, is_ca=True,
                                      startdate='20200101000000Z', enddate='20200102000000Z')
        not_a_ca = issued(root, 'not-a-ca', 'root', *root_ca, is_ca=False, san='DNS:localhost')

        def leaf(name: str, issuer: str, issuer_pair: tuple[Path, Path], **options) -> tuple[Path, Path]:
            return issued(root, name, issuer, *issuer_pair, **options)

        identities = {
            'dns': leaf('dns', 'root', root_ca, san='DNS:localhost'),
            'ip': leaf('ip', 'root', root_ca, san='IP:127.0.0.1'),
            'wrong': leaf('wrong', 'root', root_ca, san='DNS:wrong.invalid,IP:127.0.0.2'),
            'dns-ip': leaf('dns-ip', 'root', root_ca, san='DNS:127.0.0.1'),
            'v4-only': leaf('v4-only', 'inter', intermediate, san='DNS:localhost,IP:127.0.0.1'),
            'v6-only': leaf('v6-only', 'inter', intermediate, san='DNS:localhost,IP:::1'),
            'chained': leaf('chained', 'inter', intermediate,
                            san='DNS:localhost,IP:127.0.0.1,IP:::1'),
            'path-limited-leaf': leaf('path-limited-leaf', 'path-limited-inter',
                                      path_limited_intermediate, san='DNS:localhost'),
            'path-too-deep': leaf('path-too-deep', 'subordinate-inter',
                                  subordinate_intermediate, san='DNS:localhost'),
            'expired': leaf('expired', 'inter', intermediate, san='DNS:localhost',
                            startdate='20200101000000Z', enddate='20200102000000Z'),
            'future': leaf('future', 'inter', intermediate, san='DNS:localhost',
                           startdate='20990101000000Z', enddate='20990201000000Z'),
            'expired-issuer': leaf('expired-issuer', 'expired-inter', expired_intermediate,
                                   san='DNS:localhost'),
            'bad-issuer': leaf('bad-issuer', 'not-a-ca', not_a_ca, san='DNS:localhost'),
            'default': leaf('default', 'root', root_ca, san='DNS:other.invalid'),
            'crl-revoked': leaf('crl-revoked', 'root', root_ca,
                                san='DNS:localhost,IP:127.0.0.1'),
            'crl-control': leaf('crl-control', 'root', root_ca,
                                san='DNS:localhost,IP:127.0.0.1'),
        }
        # The full-chain CRL hierarchy: two intermediates under the root and a
        # leaf under each, so every level of a chain can be checked against
        # its issuer's CRL and a revoked intermediate is observable below its
        # own clean leaves. The revocations land in their issuers' databases
        # (int-b's entry is in the root's), then every issuer generates its
        # CRL, and the bundles are the trust stores the engine and Python load.
        full_int_a = issued(root, 'full-int-a', 'root', *root_ca, is_ca=True)
        full_int_b = issued(root, 'full-int-b', 'root', *root_ca, is_ca=True)
        full_leaf_a = leaf('full-leaf-a', 'full-int-a', full_int_a,
                           san='DNS:localhost,IP:127.0.0.1')
        full_leaf_b = leaf('full-leaf-b', 'full-int-a', full_int_a,
                           san='DNS:localhost,IP:127.0.0.1')
        full_leaf_c = leaf('full-leaf-c', 'full-int-b', full_int_b,
                           san='DNS:localhost,IP:127.0.0.1')
        openssl('ca', '-batch', '-config', str(ca_config(root, 'full-int-a', *full_int_a)),
                '-revoke', str(full_leaf_b[0]), '-crl_reason', 'keyCompromise')
        openssl('ca', '-batch', '-config', str(ca_config(root, 'root', *root_ca)),
                '-revoke', str(full_int_b[0]), '-crl_reason', 'keyCompromise')
        root_crl = root / 'full-root.crl.pem'
        int_a_crl = root / 'full-int-a.crl.pem'
        int_b_crl = root / 'full-int-b.crl.pem'
        openssl('ca', '-batch', '-config', str(ca_config(root, 'root', *root_ca)),
                '-gencrl', '-crldays', '2', '-out', str(root_crl))
        openssl('ca', '-batch', '-config', str(ca_config(root, 'full-int-a', *full_int_a)),
                '-gencrl', '-crldays', '2', '-out', str(int_a_crl))
        openssl('ca', '-batch', '-config', str(ca_config(root, 'full-int-b', *full_int_b)),
                '-gencrl', '-crldays', '2', '-out', str(int_b_crl))
        revocation_bundle = revoke_and_bundle(root, 'root', root_ca,
                                              identities['crl-revoked'][0])
        def trust_bundle(name: str, crls: list[Path]) -> Path:
            """The root certificate plus the CRLs named: one store, one file."""
            path = root / name
            path.write_bytes(root_ca[0].read_bytes()
                             + b''.join(crl.read_bytes() for crl in crls))
            return path
        full_bundle = trust_bundle('full-trust.pem', [root_crl, int_a_crl])
        full_no_root_crl = trust_bundle('full-trust-no-root-crl.pem', [int_a_crl])
        full_no_int_crl = trust_bundle('full-trust-no-int-crl.pem', [root_crl])
        full_int_b_bundle = trust_bundle('full-trust-int-b.pem', [root_crl, int_b_crl])
        # Phase 1271: what a chain carries besides names, dates and CRLs —
        # who may sign, who may serve TLS, which names a CA admits, a
        # signature that is not the issuer's, and an extension no client is
        # required to understand. Phase 1285 adds explicit iPAddress subtree
        # controls. Each is built here so Python's ssl and the engine meet the
        # same bytes.
        purpose_inter = issued(root, 'purpose-inter', 'root', *root_ca, is_ca=True,
                               key_usage='digitalSignature,keyEncipherment')
        purpose_leaf = issued(root, 'purpose-leaf', 'purpose-inter', *purpose_inter,
                              san='DNS:localhost')
        serving_leaf = issued(root, 'serving-leaf', 'root', *root_ca,
                              san='DNS:localhost', key_usage='cRLSign')
        client_auth_leaf = issued(root, 'client-auth-leaf', 'root', *root_ca,
                                  san='DNS:localhost', eku='clientAuth')
        client_auth_inter = issued(root, 'client-auth-inter', 'root', *root_ca,
                                   is_ca=True, eku='clientAuth')
        client_auth_inter_leaf = issued(root, 'client-auth-inter-leaf',
                                        'client-auth-inter', *client_auth_inter,
                                        san='DNS:localhost')
        permitted_inter = issued(root, 'permitted-inter', 'root', *root_ca, is_ca=True,
                                 name_constraints='permitted;DNS:other.example')
        permitted_leaf = issued(root, 'permitted-leaf', 'permitted-inter',
                                *permitted_inter, san='DNS:localhost')
        excluded_inter = issued(root, 'excluded-inter', 'root', *root_ca, is_ca=True,
                                name_constraints='excluded;DNS:localhost')
        excluded_leaf = issued(root, 'excluded-leaf', 'excluded-inter',
                               *excluded_inter, san='DNS:localhost')
        constrained_inter = issued(root, 'constrained-inter', 'root', *root_ca,
                                   is_ca=True, name_constraints='permitted;DNS:localhost')
        constrained_leaf = issued(root, 'constrained-leaf', 'constrained-inter',
                                  *constrained_inter, san='DNS:localhost,IP:127.0.0.1')
        # Phase 1285: NameConstraints has a separate iPAddress representation
        # (network address plus mask), so exercise a matching subnet, an
        # address outside a permitted subnet and an address inside an excluded
        # subnet. The leaf carries an IP SAN, not a DNS alias for the address.
        permitted_ip_inter = issued(
            root, 'permitted-ip-inter', 'root', *root_ca, is_ca=True,
            name_constraints='permitted;IP:127.0.0.0/255.255.255.0')
        permitted_ip_leaf = issued(root, 'permitted-ip-leaf', 'permitted-ip-inter',
                                   *permitted_ip_inter, san='IP:127.0.0.1')
        outside_ip_inter = issued(
            root, 'outside-ip-inter', 'root', *root_ca, is_ca=True,
            name_constraints='permitted;IP:192.0.2.0/255.255.255.0')
        outside_ip_leaf = issued(root, 'outside-ip-leaf', 'outside-ip-inter',
                                 *outside_ip_inter, san='IP:127.0.0.1')
        excluded_ip_inter = issued(
            root, 'excluded-ip-inter', 'root', *root_ca, is_ca=True,
            name_constraints='excluded;IP:127.0.0.0/255.0.0.0')
        excluded_ip_leaf = issued(root, 'excluded-ip-leaf', 'excluded-ip-inter',
                                  *excluded_ip_inter, san='IP:127.0.0.1')
        permitted_ip6_inter = issued(
            root, 'permitted-ip6-inter', 'root', *root_ca, is_ca=True,
            name_constraints='permitted;IP:0:0:0:0:0:0:0:1/'
                             'ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff')
        permitted_ip6_leaf = issued(root, 'permitted-ip6-leaf', 'permitted-ip6-inter',
                                    *permitted_ip6_inter, san='IP:0:0:0:0:0:0:0:1')
        outside_ip6_inter = issued(
            root, 'outside-ip6-inter', 'root', *root_ca, is_ca=True,
            name_constraints='permitted;IP:2001:db8:0:0:0:0:0:0/'
                             'ffff:ffff:ffff:ffff::')
        outside_ip6_leaf = issued(root, 'outside-ip6-leaf', 'outside-ip6-inter',
                                  *outside_ip6_inter, san='IP:0:0:0:0:0:0:0:1')
        excluded_ip6_inter = issued(
            root, 'excluded-ip6-inter', 'root', *root_ca, is_ca=True,
            name_constraints='excluded;IP:0:0:0:0:0:0:0:1/'
                             'ffff:ffff:ffff:ffff:ffff:ffff:ffff:ffff')
        excluded_ip6_leaf = issued(root, 'excluded-ip6-leaf', 'excluded-ip6-inter',
                                   *excluded_ip6_inter, san='IP:0:0:0:0:0:0:0:1')
        # Phase 1301: exercise the rfc822Name and uniformResourceIdentifier
        # forms independently of the DNS name used for TLS identity. A
        # leading-dot constraint admits a subdomain, while the outside and
        # excluded SANs must fail with the corresponding subtree errors.
        permitted_email_inter = issued(
            root, 'permitted-email-inter', 'root', *root_ca, is_ca=True,
            name_constraints='permitted;email:.example.test')
        permitted_email_leaf = issued(
            root, 'permitted-email-leaf', 'permitted-email-inter',
            *permitted_email_inter,
            san='DNS:localhost,email:ops@api.example.test')
        outside_email_leaf = issued(
            root, 'outside-email-leaf', 'permitted-email-inter',
            *permitted_email_inter,
            san='DNS:localhost,email:ops@outside.test')
        excluded_email_inter = issued(
            root, 'excluded-email-inter', 'root', *root_ca, is_ca=True,
            name_constraints='excluded;email:blocked.test')
        excluded_email_leaf = issued(
            root, 'excluded-email-leaf', 'excluded-email-inter',
            *excluded_email_inter,
            san='DNS:localhost,email:ops@blocked.test')
        permitted_uri_inter = issued(
            root, 'permitted-uri-inter', 'root', *root_ca, is_ca=True,
            name_constraints='permitted;URI:.example.test')
        permitted_uri_leaf = issued(
            root, 'permitted-uri-leaf', 'permitted-uri-inter',
            *permitted_uri_inter,
            san='DNS:localhost,URI:https://api.example.test/resource')
        outside_uri_leaf = issued(
            root, 'outside-uri-leaf', 'permitted-uri-inter',
            *permitted_uri_inter,
            san='DNS:localhost,URI:https://outside.test/resource')
        excluded_uri_inter = issued(
            root, 'excluded-uri-inter', 'root', *root_ca, is_ca=True,
            name_constraints='excluded;URI:blocked.test')
        excluded_uri_leaf = issued(
            root, 'excluded-uri-leaf', 'excluded-uri-inter',
            *excluded_uri_inter,
            san='DNS:localhost,URI:https://blocked.test/resource')
        # Phase 1324: a `dirName` subtree constrains the subject DN, which
        # is not a SAN at all — the leaf's subject is set explicitly (the
        # builder's default is CN=<fixture>) and its DNS SAN keeps TLS
        # identity separate, as in Phase 1301. And the constraint may be
        # marked critical, as RFC 5280 requires: admit and refuse through
        # the critical form too.
        permitted_dn_inter = issued(
            root, 'permitted-dn-inter', 'root', *root_ca, is_ca=True,
            name_constraints='permitted;dirName:permitted_dn',
            dir_name_section=('permitted_dn', 'O = Example Test'))
        permitted_dn_leaf = issued(
            root, 'permitted-dn-leaf', 'permitted-dn-inter', *permitted_dn_inter,
            san='DNS:localhost', subject='/O=Example Test/CN=localhost')
        outside_dn_leaf = issued(
            root, 'outside-dn-leaf', 'permitted-dn-inter', *permitted_dn_inter,
            san='DNS:localhost', subject='/O=Outside Test/CN=localhost')
        excluded_dn_inter = issued(
            root, 'excluded-dn-inter', 'root', *root_ca, is_ca=True,
            name_constraints='excluded;dirName:excluded_dn',
            dir_name_section=('excluded_dn', 'O = Blocked Test'))
        excluded_dn_leaf = issued(
            root, 'excluded-dn-leaf', 'excluded-dn-inter', *excluded_dn_inter,
            san='DNS:localhost', subject='/O=Blocked Test/CN=localhost')
        critical_permitted_inter = issued(
            root, 'critical-permitted-inter', 'root', *root_ca, is_ca=True,
            name_constraints='permitted;DNS:localhost',
            name_constraints_critical=True)
        critical_permitted_leaf = issued(
            root, 'critical-permitted-leaf', 'critical-permitted-inter',
            *critical_permitted_inter, san='DNS:localhost')
        critical_excluded_inter = issued(
            root, 'critical-excluded-inter', 'root', *root_ca, is_ca=True,
            name_constraints='excluded;DNS:localhost',
            name_constraints_critical=True)
        critical_excluded_leaf = issued(
            root, 'critical-excluded-leaf', 'critical-excluded-inter',
            *critical_excluded_inter, san='DNS:localhost')
        tampered_leaf = issued(root, 'tampered-leaf', 'root', *root_ca,
                               san='DNS:localhost')
        tampered_copy = tamper_signature(tampered_leaf[0], root / 'tampered-leaf-bad.crt')
        unhandled_leaf = issued(root, 'unhandled-leaf', 'root', *root_ca,
                                san='DNS:localhost',
                                extra_line='1.2.3.4.5.6.7.8.901 = critical,'
                                           'ASN1:UTF8STRING:probe')
        proxy_tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        proxy_tls.load_cert_chain(*identities['ip'])
        wrong_proxy_tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        wrong_proxy_tls.load_cert_chain(*identities['dns'])
        served = {
            'chained': chain_file(root, 'chained', [identities['chained'][0], intermediate[0]]),
            'path-limited-leaf': chain_file(
                root, 'path-limited-leaf',
                [identities['path-limited-leaf'][0], path_limited_intermediate[0]]),
            'path-too-deep': chain_file(
                root, 'path-too-deep',
                [identities['path-too-deep'][0], subordinate_intermediate[0],
                 path_limited_intermediate[0]]),
            'expired': chain_file(root, 'expired', [identities['expired'][0], intermediate[0]]),
            'future': chain_file(root, 'future', [identities['future'][0], intermediate[0]]),
            'expired-issuer': chain_file(root, 'expired-issuer',
                                         [identities['expired-issuer'][0], expired_intermediate[0]]),
            'bad-issuer': chain_file(root, 'bad-issuer', [identities['bad-issuer'][0], not_a_ca[0]]),
            'v4-only': chain_file(root, 'v4-only', [identities['v4-only'][0], intermediate[0]]),
            'v6-only': chain_file(root, 'v6-only', [identities['v6-only'][0], intermediate[0]]),
            'crl-revoked': chain_file(root, 'crl-revoked', [identities['crl-revoked'][0]]),
            'crl-control': chain_file(root, 'crl-control', [identities['crl-control'][0]]),
            'full-good': chain_file(root, 'full-good', [full_leaf_a[0], full_int_a[0]]),
            'full-revoked-leaf': chain_file(root, 'full-revoked-leaf',
                                            [full_leaf_b[0], full_int_a[0]]),
            'full-revoked-int': chain_file(root, 'full-revoked-int',
                                           [full_leaf_c[0], full_int_b[0]]),
            'purpose-chain': chain_file(root, 'purpose-chain',
                                        [purpose_leaf[0], purpose_inter[0]]),
            'client-auth-inter-chain': chain_file(
                root, 'client-auth-inter-chain',
                [client_auth_inter_leaf[0], client_auth_inter[0]]),
            'permitted-chain': chain_file(root, 'permitted-chain',
                                          [permitted_leaf[0], permitted_inter[0]]),
            'excluded-chain': chain_file(root, 'excluded-chain',
                                         [excluded_leaf[0], excluded_inter[0]]),
            'constrained-chain': chain_file(root, 'constrained-chain',
                                            [constrained_leaf[0], constrained_inter[0]]),
            'permitted-ip-chain': chain_file(
                root, 'permitted-ip-chain', [permitted_ip_leaf[0], permitted_ip_inter[0]]),
            'outside-ip-chain': chain_file(
                root, 'outside-ip-chain', [outside_ip_leaf[0], outside_ip_inter[0]]),
            'excluded-ip-chain': chain_file(
                root, 'excluded-ip-chain', [excluded_ip_leaf[0], excluded_ip_inter[0]]),
            'permitted-ip6-chain': chain_file(
                root, 'permitted-ip6-chain', [permitted_ip6_leaf[0], permitted_ip6_inter[0]]),
            'outside-ip6-chain': chain_file(
                root, 'outside-ip6-chain', [outside_ip6_leaf[0], outside_ip6_inter[0]]),
            'excluded-ip6-chain': chain_file(
                root, 'excluded-ip6-chain', [excluded_ip6_leaf[0], excluded_ip6_inter[0]]),
            'permitted-email-chain': chain_file(
                root, 'permitted-email-chain',
                [permitted_email_leaf[0], permitted_email_inter[0]]),
            'outside-email-chain': chain_file(
                root, 'outside-email-chain',
                [outside_email_leaf[0], permitted_email_inter[0]]),
            'excluded-email-chain': chain_file(
                root, 'excluded-email-chain',
                [excluded_email_leaf[0], excluded_email_inter[0]]),
            'permitted-uri-chain': chain_file(
                root, 'permitted-uri-chain',
                [permitted_uri_leaf[0], permitted_uri_inter[0]]),
            'outside-uri-chain': chain_file(
                root, 'outside-uri-chain',
                [outside_uri_leaf[0], permitted_uri_inter[0]]),
            'excluded-uri-chain': chain_file(
                root, 'excluded-uri-chain',
                [excluded_uri_leaf[0], excluded_uri_inter[0]]),
            'permitted-dn-chain': chain_file(
                root, 'permitted-dn-chain',
                [permitted_dn_leaf[0], permitted_dn_inter[0]]),
            'outside-dn-chain': chain_file(
                root, 'outside-dn-chain',
                [outside_dn_leaf[0], permitted_dn_inter[0]]),
            'excluded-dn-chain': chain_file(
                root, 'excluded-dn-chain',
                [excluded_dn_leaf[0], excluded_dn_inter[0]]),
            'critical-permitted-chain': chain_file(
                root, 'critical-permitted-chain',
                [critical_permitted_leaf[0], critical_permitted_inter[0]]),
            'critical-excluded-chain': chain_file(
                root, 'critical-excluded-chain',
                [critical_excluded_leaf[0], critical_excluded_inter[0]]),
        }
        # A virtual host for the SNI cases: the name `localhost` is answered by the
        # chain above, and anything else — or no name at all — by this certificate.
        virtual = {'localhost': (served['chained'], identities['chained'][1])}
        # (label, what the server hands over, its key, the URL host, the trust store,
        #  expected, the virtual host, the names the engine has to have sent)
        cases = [
            ('trusted DNS', identities['dns'][0], identities['dns'][1], 'localhost', root_ca[0],
             None, None, ['localhost']),
            ('trusted IP', identities['ip'][0], identities['ip'][1], '127.0.0.1', root_ca[0],
             None, None, []),
            ('wrong DNS (CN matches, SAN does not)', identities['wrong'][0], identities['wrong'][1],
             'localhost', root_ca[0], 'hostname mismatch', None, None),
            ('wrong IP', identities['wrong'][0], identities['wrong'][1], '127.0.0.1', root_ca[0],
             'IP address mismatch', None, None),
            ('DNS SAN is not an IP SAN', identities['dns-ip'][0], identities['dns-ip'][1],
             '127.0.0.1', root_ca[0], 'IP address mismatch', None, None),
            ('DNS-only certificate on IP URL', identities['dns'][0], identities['dns'][1],
             '127.0.0.1', root_ca[0], 'IP address mismatch', None, None),
            ('IP-only certificate on DNS URL', identities['ip'][0], identities['ip'][1],
             'localhost', root_ca[0], 'hostname mismatch', None, None),
            ('untrusted DNS', identities['dns'][0], identities['dns'][1], 'localhost',
             identities['wrong'][0], 'unable to get local issuer certificate', None, None),
            ('untrusted IP', identities['ip'][0], identities['ip'][1], '127.0.0.1',
             identities['wrong'][0], 'unable to get local issuer certificate', None, None),
            # Chains: a leaf that is not signed by the trust anchor is only accepted
            # when the server hands over the intermediate that signed it.
            ('trusted chain', served['chained'], identities['chained'][1], 'localhost', root_ca[0],
             None, None, None),
            ('chain with the intermediate missing', identities['chained'][0],
             identities['chained'][1], 'localhost', root_ca[0], 'unable to get local issuer certificate', None, None),
            ('intermediate marked not a CA', served['bad-issuer'], identities['bad-issuer'][1],
             'localhost', root_ca[0], 'invalid CA certificate', None, None),
            # A pathlen:0 intermediate can still issue leaves, but not another
            # non-self-issued CA below it.
            ('pathlen zero permits a directly issued leaf', served['path-limited-leaf'],
             identities['path-limited-leaf'][1], 'localhost', root_ca[0], None, None, None),
            ('subordinate CA exceeds intermediate path length', served['path-too-deep'],
             identities['path-too-deep'][1], 'localhost', root_ca[0],
             'path length constraint exceeded', None, None),
            # A local trust store may anchor at an intermediate or even the leaf;
            # trust still does not waive identity or validity checks.
            ('trusted intermediate without root', identities['chained'][0],
             identities['chained'][1], 'localhost', intermediate[0], None, None, None),
            ('trusted intermediate with server chain', served['chained'],
             identities['chained'][1], 'localhost', intermediate[0], None, None, None),
            ('directly trusted leaf', identities['chained'][0], identities['chained'][1],
             'localhost', identities['chained'][0], None, None, None),
            ('directly trusted wrong identity', identities['wrong'][0], identities['wrong'][1],
             'localhost', identities['wrong'][0], 'hostname mismatch', None, None),
            ('trusted intermediate expired leaf', identities['expired'][0], identities['expired'][1],
             'localhost', intermediate[0], 'certificate has expired', None, None),
            ('expired trusted intermediate', identities['expired-issuer'][0],
             identities['expired-issuer'][1], 'localhost', expired_intermediate[0],
             'certificate has expired', None, None),
            # Dates: the leaf, and separately the intermediate, outside its validity.
            ('expired certificate', served['expired'], identities['expired'][1], 'localhost',
             root_ca[0], 'certificate has expired', None, None),
            ('certificate not valid yet', served['future'], identities['future'][1], 'localhost',
             root_ca[0], 'certificate is not yet valid', None, None),
            ('expired intermediate', served['expired-issuer'], identities['expired-issuer'][1],
             'localhost', root_ca[0], 'certificate has expired', None, None),
            # IPv6: the literal is an address, so an iPAddress SAN is what has to match,
            # and an address of the other family is a different identity.
            ('trusted IPv6 literal', served['chained'], identities['chained'][1], '::1',
             root_ca[0], None, None, []),
            ('expanded IPv6 literal', served['chained'], identities['chained'][1],
             '0:0:0:0:0:0:0:1', root_ca[0], None, None, []),
            ('IPv4 SAN on an IPv6 URL', served['v4-only'], identities['v4-only'][1], '::1',
             root_ca[0], 'IP address mismatch', None, None),
            ('IPv6 SAN on an IPv4 URL', served['v6-only'], identities['v6-only'][1], '127.0.0.1',
             root_ca[0], 'IP address mismatch', None, None),
            # SNI: a name is sent for a DNS host and never for a literal, so the
            # virtual host answers `localhost` and refuses the other name.
            ('virtual host chosen by SNI', identities['default'][0], identities['default'][1],
             'localhost', root_ca[0], None, virtual, ['localhost']),
            ('literal URL gets no name and the default certificate', identities['default'][0],
             identities['default'][1], '127.0.0.1', root_ca[0], 'IP address mismatch', virtual, []),
            # Phase 1271: purpose and DNS name constraints. An intermediate
            # that cannot sign, a certificate whose key usage or extended key
            # usage is not for serving TLS, a CA that admits only other names,
            # one that refuses the served name, and one that admits it — the
            # control, so a constraint that refuses everything cannot pass as
            # coverage. Every `expected` reason is what Python's ssl answered
            # for the same bytes when the fixture was written, and the run
            # repeats it.
            ('intermediate without keyCertSign', served['purpose-chain'], purpose_leaf[1],
             'localhost', root_ca[0], 'invalid CA certificate', None, None),
            ('leaf keyUsage is not for serving', serving_leaf[0], serving_leaf[1],
             'localhost', root_ca[0], 'unsuitable certificate purpose', None, None),
            ('leaf extendedKeyUsage is clientAuth', client_auth_leaf[0],
             client_auth_leaf[1], 'localhost', root_ca[0],
             'unsuitable certificate purpose', None, None),
            ('intermediate extendedKeyUsage is clientAuth', served['client-auth-inter-chain'],
             client_auth_inter_leaf[1], 'localhost', root_ca[0],
             'unsuitable certificate purpose', None, None),
            ('name constraint permits another name', served['permitted-chain'],
             permitted_leaf[1], 'localhost', root_ca[0],
             'permitted subtree violation', None, None),
            ('name constraint excludes the served name', served['excluded-chain'],
             excluded_leaf[1], 'localhost', root_ca[0],
             'excluded subtree violation', None, None),
            ('name constraint admits the served name', served['constrained-chain'],
             constrained_leaf[1], 'localhost', root_ca[0], None, None, None),
            # Phase 1285: use an IP URL and an iPAddress SAN so these exercise
            # the address subtree, not a DNS name that happens to look numeric.
            ('IP name constraint permits its subnet', served['permitted-ip-chain'],
             permitted_ip_leaf[1], '127.0.0.1', root_ca[0], None, None, None),
            ('IP name constraint rejects outside its permitted subnet',
             served['outside-ip-chain'], outside_ip_leaf[1], '127.0.0.1', root_ca[0],
             'permitted subtree violation', None, None),
            ('IP name constraint rejects its excluded subnet',
             served['excluded-ip-chain'], excluded_ip_leaf[1], '127.0.0.1', root_ca[0],
             'excluded subtree violation', None, None),
            ('IPv6 name constraint permits loopback', served['permitted-ip6-chain'],
             permitted_ip6_leaf[1], '::1', root_ca[0], None, None, None),
            ('IPv6 name constraint rejects outside its permitted subnet',
             served['outside-ip6-chain'], outside_ip6_leaf[1], '::1', root_ca[0],
             'permitted subtree violation', None, None),
            ('IPv6 name constraint rejects its excluded address',
             served['excluded-ip6-chain'], excluded_ip6_leaf[1], '::1', root_ca[0],
             'excluded subtree violation', None, None),
            # Phase 1301: RFC822 and URI constraints apply to their respective
            # SAN forms, independently of the localhost DNS identity.
            ('RFC822 name constraint permits a mailbox in a permitted subdomain',
             served['permitted-email-chain'], permitted_email_leaf[1], 'localhost',
             root_ca[0], None, None, None),
            ('RFC822 name constraint rejects a mailbox outside the permitted subtree',
             served['outside-email-chain'], outside_email_leaf[1], 'localhost',
             root_ca[0], 'permitted subtree violation', None, None),
            ('RFC822 name constraint rejects a mailbox in an excluded domain',
             served['excluded-email-chain'], excluded_email_leaf[1], 'localhost',
             root_ca[0], 'excluded subtree violation', None, None),
            ('URI name constraint permits a URI in a permitted subdomain',
             served['permitted-uri-chain'], permitted_uri_leaf[1], 'localhost',
             root_ca[0], None, None, None),
            ('URI name constraint rejects a URI outside the permitted subtree',
             served['outside-uri-chain'], outside_uri_leaf[1], 'localhost',
             root_ca[0], 'permitted subtree violation', None, None),
            ('URI name constraint rejects a URI in an excluded domain',
             served['excluded-uri-chain'], excluded_uri_leaf[1], 'localhost',
             root_ca[0], 'excluded subtree violation', None, None),
            # Phase 1324: the same three verdicts over the subject DN, where
            # the constrained name is the DN itself, and two over a critical
            # `nameConstraints` (admit, then refuse).
            ('subject-DN name constraint permits a DN in its permitted subtree',
             served['permitted-dn-chain'], permitted_dn_leaf[1], 'localhost',
             root_ca[0], None, None, None),
            ('subject-DN name constraint rejects a DN outside the permitted subtree',
             served['outside-dn-chain'], outside_dn_leaf[1], 'localhost',
             root_ca[0], 'permitted subtree violation', None, None),
            ('subject-DN name constraint rejects a DN in an excluded subtree',
             served['excluded-dn-chain'], excluded_dn_leaf[1], 'localhost',
             root_ca[0], 'excluded subtree violation', None, None),
            ('critical name constraint admits the served name',
             served['critical-permitted-chain'], critical_permitted_leaf[1],
             'localhost', root_ca[0], None, None, None),
            ('critical name constraint rejects the served name',
             served['critical-excluded-chain'], critical_excluded_leaf[1],
             'localhost', root_ca[0], 'excluded subtree violation', None, None),
            ('certificate signature is not the issuer\'s', tampered_copy, tampered_leaf[1],
             'localhost', root_ca[0], 'certificate signature failure', None, None),
            ('unhandled critical extension', unhandled_leaf[0], unhandled_leaf[1],
             'localhost', root_ca[0], 'unhandled critical extension', None, None),
        ]
        # `expected` is now the *reason* the fixture must be refused for, and
        # None means it must be accepted. Holding each fixture to a named
        # reason is the whole point: before this, five different faults all
        # counted as "rejected", so a fixture that failed for the wrong reason
        # passed exactly like one that failed for the right one.
        for label, certificates, key, host, trust, expected, virtual, names in cases:
            address = '::1' if ':' in host else '127.0.0.1'
            with server(certificates, key, address, virtual) as (port, _, _):
                reference = oracle(port, host, trust)
                reference_reason = reason(port, host, trust)
            with server(certificates, key, address, virtual) as (port, requests, seen):
                env = os.environ.copy()
                env.pop('LITEBIRD_SSL_CRL_CHECK', None)
                env['LITEBIRD_SSL_CA_FILE'] = str(trust)
                result = subprocess.run([binary, '--dump-dom', url_for(host, port)],
                                        env=env, capture_output=True, timeout=15)
            accepted = result.returncode == 0 and MARKER in result.stdout
            reported = engine_reason(result.stderr)
            rejected = (result.returncode == 1 and not requests and reported is not None)
            sent = seen if names is not None else None
            if expected is None:
                ok = accepted and reference_reason == 'OK'
            else:
                # The engine has to have refused it for the same reason the
                # certificate oracle did, and to have said which. A refusal
                # whose code disagrees is a different failure wearing the right
                # fixture's clothes.
                wanted = CODE_FOR_REASON.get(reference_reason)
                ok = (rejected and reference_reason == expected and
                      reported is not None and (wanted is None or reported[0] == wanted))
            ok = ok and (names is None or sent == names)
            failures += not ok
            if expected is not None and reference_reason != expected:
                # The fixture itself is wrong: it does not fail for the reason
                # it was built to fail for, so it proves nothing about that
                # reason however the engine answers.
                detail = f'FIXTURE IS WRONG: refused as {reference_reason!r}, built as {expected!r}'
                failures += 1
            else:
                if accepted:
                    verdict = 'Litebird loaded it'
                elif reported is None:
                    verdict = 'Litebird refused it without a reason'
                else:
                    verdict = f'Litebird refused it: code {reported[0]} {reported[1]}'.strip()
                detail = f'Python={reference_reason}, {verdict}'
            if names is not None:
                detail += f', SNI={sent}'
            print(f'{"PASS" if ok else "FAIL"} {label}: {detail}')
            if not ok:
                print(result.stderr.decode(errors='replace')[:2000])

        # CRL checking is opt-in because the default system trust store normally
        # has no current CRLs. The same root+CRL bundle is loaded by Python and
        # the engine, and the unrevoked sibling proves the CRL is usable rather
        # than merely causing every certificate to fail closed.
        crl_cases = [
            ('unrevoked certificate passes CRL checking', served['crl-control'],
             identities['crl-control'][1], None, revocation_bundle),
            ('revoked certificate fails CRL checking', served['crl-revoked'],
             identities['crl-revoked'][1], 'certificate revoked', revocation_bundle),
        ]
        # Phase 1614: the CRL's own dates. A CRL is a signed statement with a
        # window of its own, and every CRL in this run so far was made for the
        # next two days: a CRL that expired yesterday, and one that is not
        # valid until tomorrow, were not fixtures that could be built at all.
        # The two are held to OpenSSL's own answers for them — 12 and 11 —
        # and to the wording the table learned from `openssl verify`.
        dated_bundles = []
        try:
            now = datetime.datetime.now(datetime.timezone.utc)
            expired_crl = dated_crl(root, 'root', root_ca, 'root-expired.crl.pem',
                                    now - datetime.timedelta(days=3),
                                    now - datetime.timedelta(days=2))
            future_crl = dated_crl(root, 'root', root_ca, 'root-future.crl.pem',
                                   now + datetime.timedelta(days=2),
                                   now + datetime.timedelta(days=3))
        except RuntimeError as error:
            print(f'SKIP the CRL dates: this openssl cannot write a CRL\'s own dates '
                  f'({error})')
        else:
            expired_bundle = root / 'root-trust-expired-crl.pem'
            expired_bundle.write_bytes(root_ca[0].read_bytes() + expired_crl.read_bytes())
            future_bundle = root / 'root-trust-future-crl.pem'
            future_bundle.write_bytes(root_ca[0].read_bytes() + future_crl.read_bytes())
            dated_bundles = [(expired_bundle, 'CRL has expired', 'a CRL that has expired'),
                             (future_bundle, 'CRL is not yet valid',
                              'a CRL that is not yet valid')]
        for trust, why, label in dated_bundles:
            crl_cases.append(
                (f'{label} is refused', served['crl-control'],
                 identities['crl-control'][1], why, trust))
        # Phase 1689: a signed CRL with a malformed nextUpdate field — code 16,
        # 'format error in CRL's nextUpdate field', distinct from a bad
        # signature (8) and from an expired one (12).
        malformed_crl = malformed_next_update_crl(
            root, 'root', root_ca, 'root-malformed.crl.pem')
        malformed_bundle = root / 'root-trust-malformed-crl.pem'
        malformed_bundle.write_bytes(root_ca[0].read_bytes() + malformed_crl.read_bytes())
        crl_cases.append(
            ('a CRL with a malformed nextUpdate is refused', served['crl-control'],
             identities['crl-control'][1], "format error in CRL's nextUpdate field",
             malformed_bundle))
        for label, certificates, key, expected, trust in crl_cases:
            with server(certificates, key, '127.0.0.1') as (port, _, _):
                reference_reason = reason(port, '127.0.0.1', trust, crl_check=True)
            with server(certificates, key, '127.0.0.1') as (port, requests, _):
                env = os.environ.copy()
                env['LITEBIRD_SSL_CA_FILE'] = str(trust)
                env['LITEBIRD_SSL_CRL_CHECK'] = '1'
                result = subprocess.run([binary, '--dump-dom', url_for('127.0.0.1', port)],
                                        env=env, capture_output=True, timeout=15)
            accepted = result.returncode == 0 and MARKER in result.stdout
            reported = engine_reason(result.stderr)
            rejected = result.returncode == 1 and not requests and reported is not None
            if expected is None:
                ok = accepted and reference_reason == 'OK'
            else:
                wanted = CODE_FOR_REASON.get(reference_reason)
                ok = (rejected and reference_reason == expected and reported is not None and
                      (wanted is None or reported[0] == wanted))
            failures += not ok
            if expected is not None and reference_reason != expected:
                detail = f'FIXTURE IS WRONG: refused as {reference_reason!r}, built as {expected!r}'
                failures += 1
            else:
                if accepted:
                    verdict = 'Litebird loaded it'
                elif reported is None:
                    verdict = 'Litebird refused it without a reason'
                else:
                    verdict = f'Litebird refused it: code {reported[0]} {reported[1]}'.strip()
                detail = f'Python={reference_reason}, {verdict}'
            print(f'{"PASS" if ok else "FAIL"} {label}: {detail}')
            if not ok:
                print(result.stderr.decode(errors='replace')[:2000])

        # The full chain's CRL check: every certificate below the anchor is
        # checked against a CRL from its issuer, and one whose issuer's CRL is
        # not in the store is refused (unable to get certificate CRL) — a
        # missing CRL is not a pass. The anchor itself is exempt, which is why
        # the leaf-only cases above answer as they did. Python's ssl answers
        # with VERIFY_CRL_CHECK_CHAIN here, and the bundles each carry a CRL
        # for every issuer a chain walks through.
        full_chain_crl_cases = [
            ('full-chain CRLs: an unrevoked chain passes', served['full-good'],
             full_leaf_a[1], full_bundle, None),
            ('full-chain CRLs: a revoked leaf is refused', served['full-revoked-leaf'],
             full_leaf_b[1], full_bundle, 'certificate revoked'),
            ('full-chain CRLs: a revoked intermediate is refused', served['full-revoked-int'],
             full_leaf_c[1], full_int_b_bundle, 'certificate revoked'),
            ('full-chain CRLs: the root\'s CRL missing refuses the intermediate',
             served['full-good'], full_leaf_a[1], full_no_root_crl,
             'unable to get certificate CRL'),
            ('full-chain CRLs: the intermediate\'s CRL missing refuses the leaf',
             served['full-good'], full_leaf_a[1], full_no_int_crl,
             'unable to get certificate CRL'),
        ]
        for label, certificates, key, trust, expected in full_chain_crl_cases:
            with server(certificates, key, '127.0.0.1') as (port, _, _):
                reference_reason = reason(port, '127.0.0.1', trust, crl_all=True)
            with server(certificates, key, '127.0.0.1') as (port, requests, _):
                env = os.environ.copy()
                env['LITEBIRD_SSL_CA_FILE'] = str(trust)
                env['LITEBIRD_SSL_CRL_CHECK'] = '1'
                result = subprocess.run([binary, '--dump-dom', url_for('127.0.0.1', port)],
                                        env=env, capture_output=True, timeout=15)
            accepted = result.returncode == 0 and MARKER in result.stdout
            reported = engine_reason(result.stderr)
            rejected = result.returncode == 1 and not requests and reported is not None
            if expected is None:
                ok = accepted and reference_reason == 'OK'
            else:
                wanted = CODE_FOR_REASON.get(reference_reason)
                ok = (rejected and reference_reason == expected and reported is not None and
                      (wanted is None or reported[0] == wanted))
            failures += not ok
            if expected is not None and reference_reason != expected:
                detail = f'FIXTURE IS WRONG: refused as {reference_reason!r}, built as {expected!r}'
                failures += 1
            else:
                if accepted:
                    verdict = 'Litebird loaded it'
                elif reported is None:
                    verdict = 'Litebird refused it without a reason'
                else:
                    verdict = f'Litebird refused it: code {reported[0]} {reported[1]}'.strip()
                detail = f'Python={reference_reason}, {verdict}'
            print(f'{"PASS" if ok else "FAIL"} {label}: {detail}')
            if not ok:
                print(result.stderr.decode(errors='replace')[:2000])

        # Proxy routing + CONNECT tunnel differential checks against Python stdlib
        proxy_cases = 0

        def record_proxy_case(label: str, ok: bool, detail: str) -> None:
            nonlocal failures, proxy_cases
            proxy_cases += 1
            failures += not ok
            print(f'{"PASS" if ok else "FAIL"} {label}: {detail}')

        def base_proxy_env(trust: Path | None) -> dict[str, str]:
            env = os.environ.copy()
            env.pop('LITEBIRD_SSL_CRL_CHECK', None)
            for key in ('HTTP_PROXY', 'http_proxy', 'HTTPS_PROXY', 'https_proxy',
                        'ALL_PROXY', 'all_proxy', 'NO_PROXY', 'no_proxy'):
                env[key] = ''
            if trust is not None:
                env['LITEBIRD_SSL_CA_FILE'] = str(trust)
            return env

        # 1. HTTPS_PROXY routes https:// through CONNECT and agrees with Python HTTPSConnection.set_tunnel
        with server(served['chained'], identities['chained'][1], '127.0.0.1') as (port, requests, seen):
            with proxy_server(200) as (proxy_url, proxy_port, proxy_recs):
                py_res = python_https_tunnel_oracle(proxy_port, 'localhost', port, root_ca[0])
                env = base_proxy_env(root_ca[0])
                env['HTTPS_PROXY'] = proxy_url
                res = subprocess.run([binary, '--dump-dom', url_for('localhost', port)],
                                     env=env, capture_output=True, timeout=15)
                ok = (py_res == 'OK' and res.returncode == 0 and MARKER in res.stdout and
                      seen == ['localhost', 'localhost'] and
                      len(requests) == 2 and
                      any(r['method'] == 'CONNECT' and r['target'] == f'localhost:{port}'
                          and r['status'] == 200 and 'proxy-authorization' not in r['headers']
                          for r in proxy_recs[1:]))
                record_proxy_case(
                    'HTTPS_PROXY CONNECT tunnel verifies TLS + SNI (agrees with Python)',
                    ok,
                    f'Python={py_res}, rc={res.returncode}, sni={seen}, proxy_recs={proxy_recs[1:]}')

        # 2. Wrong hostname through HTTPS CONNECT still fails TLS verification (0 HTTP requests)
        with server(identities['wrong'][0], identities['wrong'][1], '127.0.0.1') as (port, requests, _):
            with proxy_server(200) as (proxy_url, proxy_port, proxy_recs):
                py_res = python_https_tunnel_oracle(proxy_port, 'localhost', port, root_ca[0])
                env = base_proxy_env(root_ca[0])
                env['HTTPS_PROXY'] = proxy_url
                res = subprocess.run([binary, '--dump-dom', url_for('localhost', port)],
                                     env=env, capture_output=True, timeout=15)
                rep = engine_reason(res.stderr)
                ok = (py_res == 'hostname mismatch' and res.returncode == 1 and not requests and
                      rep is not None and rep[0] == CODE_FOR_REASON['hostname mismatch'] and
                      any(r['method'] == 'CONNECT' and r['target'] == f'localhost:{port}'
                          for r in proxy_recs[1:]))
                record_proxy_case(
                    'HTTPS_PROXY CONNECT refuses wrong certificate hostname (code 62)',
                    ok,
                    f'Python={py_res}, engine={rep}, reqs={len(requests)}')

        # 3. Proxy 407 on HTTPS CONNECT fails closed before TLS or origin HTTP
        with server(served['chained'], identities['chained'][1], '127.0.0.1') as (port, requests, _):
            with proxy_server(407) as (proxy_url, proxy_port, proxy_recs):
                py_res = python_https_tunnel_oracle(proxy_port, 'localhost', port, root_ca[0])
                env = base_proxy_env(root_ca[0])
                env['HTTPS_PROXY'] = proxy_url
                res = subprocess.run([binary, '--dump-dom', url_for('localhost', port)],
                                     env=env, capture_output=True, timeout=15)
                err_text = res.stderr.decode(errors='replace')
                ok = (py_res.startswith('TUNNEL_ERROR:') and res.returncode == 1 and not requests and
                      'HTTPS proxy CONNECT failed (407)' in err_text and
                      len(proxy_recs) >= 2 and proxy_recs[-1]['status'] == 407 and
                      'proxy-authorization' not in proxy_recs[-1]['headers'])
                record_proxy_case(
                    'HTTPS_PROXY 407 fails closed before TLS',
                    ok,
                    f'Python={py_res}, rc={res.returncode}, origin_reqs={len(requests)}')

        # 4. ALL_PROXY fallback + NO_PROXY bypass (differential against urllib.request.proxy_bypass)
        with server(served['chained'], identities['chained'][1], '127.0.0.1') as (port, requests, _):
            with proxy_server(200) as (proxy_url, _, proxy_recs):
                env_all = base_proxy_env(root_ca[0])
                env_all['all_proxy'] = proxy_url
                res_all = subprocess.run([binary, '--dump-dom', url_for('localhost', port)],
                                         env=env_all, capture_output=True, timeout=15)

                env_bypass = base_proxy_env(root_ca[0])
                env_bypass['HTTPS_PROXY'] = proxy_url
                env_bypass['no_proxy'] = f'.localhost:{port}'
                prev_no_proxy = os.environ.get('no_proxy')
                os.environ['no_proxy'] = f'.localhost:{port}'
                try:
                    py_bypass = urllib.request.proxy_bypass(f'localhost:{port}')
                finally:
                    if prev_no_proxy is None:
                        os.environ.pop('no_proxy', None)
                    else:
                        os.environ['no_proxy'] = prev_no_proxy
                res_bypass = subprocess.run([binary, '--dump-dom', url_for('localhost', port)],
                                            env=env_bypass, capture_output=True, timeout=15)
                ok = (py_bypass and res_all.returncode == 0 and MARKER in res_all.stdout and
                      res_bypass.returncode == 0 and MARKER in res_bypass.stdout and
                      len(proxy_recs) == 1 and proxy_recs[0]['target'] == f'localhost:{port}' and
                      len(requests) == 2)
                record_proxy_case(
                    'all_proxy routes https:// and no_proxy bypasses direct',
                    ok,
                    f'py_bypass={py_bypass}, proxy_recs={len(proxy_recs)}, origin_reqs={len(requests)}')

        # 5. Invalid HTTPS_PROXY fails closed (never falls back to direct)
        with server(served['chained'], identities['chained'][1], '127.0.0.1') as (port, requests, _):
            env = base_proxy_env(root_ca[0])
            env['HTTPS_PROXY'] = 'socks5://127.0.0.1:1080'
            res = subprocess.run([binary, '--dump-dom', url_for('localhost', port)],
                                 env=env, capture_output=True, timeout=15)
            err_text = res.stderr.decode(errors='replace')
            ok = (res.returncode == 1 and not requests and 'Invalid HTTP proxy URL' in err_text)
            record_proxy_case(
                'Invalid HTTPS_PROXY fails closed without direct fallback',
                ok,
                f'rc={res.returncode}, origin_reqs={len(requests)}')

        # 6. HTTP_PROXY sends http:// in absolute-form while HTTPS_PROXY leaves http:// direct
        with http_server('127.0.0.1') as (http_port, http_reqs):
            with proxy_server(200) as (proxy_url, _, proxy_recs):
                http_url = f'http://127.0.0.1:{http_port}/hello?q=1'
                env_p = base_proxy_env(None)
                env_p['HTTP_PROXY'] = proxy_url
                res_p = subprocess.run([binary, '--dump-dom', http_url],
                                       env=env_p, capture_output=True, timeout=15)

                env_https_only = base_proxy_env(None)
                env_https_only['HTTPS_PROXY'] = proxy_url
                res_d = subprocess.run([binary, '--dump-dom', http_url],
                                       env=env_https_only, capture_output=True, timeout=15)

                ok = (res_p.returncode == 0 and MARKER in res_p.stdout and
                      res_d.returncode == 0 and MARKER in res_d.stdout and
                      len(proxy_recs) == 1 and
                      proxy_recs[0]['request_line'] == f'GET {http_url} HTTP/1.1' and
                      proxy_recs[0]['headers'].get('host') == f'127.0.0.1:{http_port}' and
                      len(http_reqs) == 2 and
                      http_reqs[0].startswith(b'GET /hello?q=1 HTTP/1.1\r\n'))
                record_proxy_case(
                    'HTTP_PROXY uses absolute-form for http:// while HTTPS_PROXY leaves http:// direct',
                    ok,
                    f'proxy_recs={proxy_recs}, direct_reqs={len(http_reqs)}')

        # 7. An HTTPS proxy has its own verified TLS hop, then CONNECT carries
        #    the separately verified origin TLS session.
        with server(served['chained'], identities['chained'][1], '127.0.0.1') as (port, requests, seen):
            with proxy_server(200, proxy_tls) as (proxy_url, _, proxy_recs):
                env = base_proxy_env(root_ca[0])
                env['HTTPS_PROXY'] = proxy_url
                res = subprocess.run([binary, '--dump-dom', url_for('localhost', port)],
                                     env=env, capture_output=True, timeout=15)
                ok = (res.returncode == 0 and MARKER in res.stdout and
                      seen == ['localhost'] and len(requests) == 1 and
                      len(proxy_recs) == 1 and proxy_recs[0]['method'] == 'CONNECT' and
                      proxy_recs[0]['target'] == f'localhost:{port}' and
                      proxy_recs[0]['status'] == 200)
                record_proxy_case(
                    'HTTPS_PROXY verifies its own TLS hop and the nested origin TLS',
                    ok,
                    f'rc={res.returncode}, sni={seen}, proxy_recs={proxy_recs}, origin_reqs={len(requests)}')

        # 8. A trusted but wrong-name HTTPS proxy is rejected before CONNECT.
        with server(served['chained'], identities['chained'][1], '127.0.0.1') as (port, requests, _):
            with proxy_server(200, wrong_proxy_tls) as (proxy_url, _, proxy_recs):
                env = base_proxy_env(root_ca[0])
                env['HTTPS_PROXY'] = proxy_url
                res = subprocess.run([binary, '--dump-dom', url_for('localhost', port)],
                                     env=env, capture_output=True, timeout=15)
                rep = engine_reason(res.stderr)
                ok = (res.returncode == 1 and not requests and not proxy_recs and
                      rep is not None and rep[0] == CODE_FOR_REASON['IP address mismatch'])
                record_proxy_case(
                    'HTTPS_PROXY refuses a certificate for the wrong proxy identity before CONNECT',
                    ok,
                    f'engine={rep}, proxy_recs={len(proxy_recs)}, origin_reqs={len(requests)}')

        # 9. The origin identity is checked inside an otherwise trusted HTTPS
        #    proxy tunnel; the proxy must not make a wrong origin cert trusted.
        with server(identities['wrong'][0], identities['wrong'][1], '127.0.0.1') as (port, requests, _):
            with proxy_server(200, proxy_tls) as (proxy_url, _, proxy_recs):
                env = base_proxy_env(root_ca[0])
                env['HTTPS_PROXY'] = proxy_url
                res = subprocess.run([binary, '--dump-dom', url_for('localhost', port)],
                                     env=env, capture_output=True, timeout=15)
                rep = engine_reason(res.stderr)
                ok = (res.returncode == 1 and not requests and
                      rep is not None and rep[0] == CODE_FOR_REASON['hostname mismatch'] and
                      len(proxy_recs) == 1 and proxy_recs[0]['method'] == 'CONNECT' and
                      proxy_recs[0]['status'] == 200)
                record_proxy_case(
                    'HTTPS_PROXY tunnel still refuses a wrong origin certificate',
                    ok,
                    f'engine={rep}, proxy_recs={len(proxy_recs)}, origin_reqs={len(requests)}')

        print(f'{len(cases) + len(crl_cases) + len(full_chain_crl_cases) + proxy_cases} HTTPS cases; {failures} failure(s).')
    return int(bool(failures))


if __name__ == '__main__':
    raise SystemExit(main())
