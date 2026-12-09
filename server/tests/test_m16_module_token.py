"""D9 (CBFEM): token de direito do modulo `analise_numerica` (Ed25519, assinado pelo servidor).

Contrato: rota nova e ADITIVA /license/module-token; login e heartbeat nao mudam. O token tem typ proprio e dominio de
assinatura proprio: um token de licenca nao vale como direito e o direito nao vale como licenca.
"""
import hashlib
import json
import time

import pytest
from sqlalchemy import select

from app import crypto, totp
from app.db import Base, SessionLocal, engine
from app.models import AuditLog, License
from app.users import create_user_with_license
from helpers import INTEG

EMAIL, PW, CPF, FP = "modulo@exemplo.com", "uma-senha-forte-123", "52998224725", "a" * 64
ADMIN, APW, ACPF = "admin-mod@structura.local", "admin-forte-seguro-123", "12345678909"


def _login(client, secret):
    r = client.post("/auth/login", json={"email": EMAIL, "password": PW, "cpf": CPF, "fingerprint": FP,
                                          "integrity": dict(INTEG), "totp": totp.code_at(secret)})
    assert r.status_code == 200, r.text
    return r.json()


@pytest.fixture()
def ctx(client):
    db = SessionLocal()
    p = create_user_with_license(db, EMAIL, PW, CPF)
    db.commit()
    secret = p.totp_secret
    db.close()
    login = _login(client, secret)
    return {"token": login["license_token"], "login": login}


def _grant(modules):
    db = SessionLocal()
    lic = db.scalars(select(License)).first()
    lic.modules = modules
    db.commit()
    db.close()


def _req(token, **over):
    body = {"license_token": token, "fingerprint": FP, "integrity": dict(INTEG), "module": "analise_numerica",
            "engine_version": "0.2"}
    body.update(over)
    return body


def test_without_the_right_is_refused_and_nothing_is_issued(client, ctx):
    r = client.post("/license/module-token", json=_req(ctx["token"]))
    assert r.status_code == 403 and r.json()["detail"] == "MODULE_NOT_LICENSED"
    assert "entitlement_token" not in r.text


def test_with_the_right_the_token_carries_the_bound_claims(client, ctx):
    _grant("analise_numerica")
    r = client.post("/license/module-token", json=_req(ctx["token"]))
    assert r.status_code == 200, r.text
    body = r.json()
    p = crypto.verify_module_token(body["entitlement_token"])
    assert p is not None
    assert p["typ"] == "cbfem-entitlement"
    assert p["mod"] == ["analise_numerica"]
    assert p["fp"] == hashlib.sha256(FP.encode()).hexdigest()
    assert p["eng"] == "0.2"
    assert p["lic"] == ctx["login"]["license_id"] and p["uid"] == ctx["login"]["user_id"]
    assert p["exp"] - p["iat"] == crypto.settings.TOKEN_TTL_SECONDS
    assert abs(p["iat"] - time.time()) < 30
    assert body["expires_at"]


def test_each_issue_has_its_own_nonce(client, ctx):
    _grant("analise_numerica")
    a = crypto.verify_module_token(client.post("/license/module-token", json=_req(ctx["token"])).json()["entitlement_token"])
    b = crypto.verify_module_token(client.post("/license/module-token", json=_req(ctx["token"])).json()["entitlement_token"])
    assert a["nonce"] != b["nonce"] and len(a["nonce"]) >= 16


def test_license_token_is_not_an_entitlement_and_vice_versa(client, ctx):
    _grant("analise_numerica")
    ent = client.post("/license/module-token", json=_req(ctx["token"])).json()["entitlement_token"]
    assert crypto.verify_module_token(ctx["token"]) is None
    assert crypto.verify_token(ent) is None
    # e o direito nao serve como licenca em nenhuma rota
    hb = client.post("/license/heartbeat", json={"license_token": ent, "fingerprint": FP, "integrity": dict(INTEG)})
    assert hb.status_code == 403


def test_tampered_or_expired_entitlement_is_refused(client, ctx):
    _grant("analise_numerica")
    ent = client.post("/license/module-token", json=_req(ctx["token"])).json()["entitlement_token"]
    body, sig = ent.split(".", 1)
    forged = json.loads(crypto._b64d(body))
    forged["mod"] = ["analise_numerica", "outro"]
    raw = json.dumps(forged, separators=(",", ":"), sort_keys=True).encode()
    assert crypto.verify_module_token(crypto._b64e(raw) + "." + sig) is None
    old, _ = crypto.issue_module_token({"lic": 1, "uid": 1, "mod": ["analise_numerica"], "fp": "x", "eng": "0.2"}, -5)
    assert crypto.verify_module_token(old) is None


def test_suspended_license_gets_no_token(client, ctx):
    _grant("analise_numerica")
    db = SessionLocal()
    db.scalars(select(License)).first().status = "suspensa"
    db.commit()
    db.close()
    r = client.post("/license/module-token", json=_req(ctx["token"]))
    assert r.status_code == 403 and r.json()["detail"] in ("LICENSE_SUSPENDED", "LICENSE_INVALID")
    assert "entitlement_token" not in r.text


def test_wrong_device_and_garbage_are_refused(client, ctx):
    _grant("analise_numerica")
    assert client.post("/license/module-token", json=_req(ctx["token"], fingerprint="b" * 64)).status_code == 403
    assert client.post("/license/module-token", json=_req("x" * 40)).status_code == 403


def test_unknown_module_and_missing_fields_are_rejected_by_the_schema(client, ctx):
    _grant("analise_numerica")
    assert client.post("/license/module-token", json=_req(ctx["token"], module="calculo")).status_code == 422
    bad = _req(ctx["token"])
    del bad["engine_version"]
    assert client.post("/license/module-token", json=bad).status_code == 422


def test_each_issue_is_audited_without_personal_data(client, ctx):
    _grant("analise_numerica")
    client.post("/license/module-token", json=_req(ctx["token"]))
    client.post("/license/module-token", json=_req(ctx["token"], fingerprint="b" * 64))
    db = SessionLocal()
    rows = db.scalars(select(AuditLog).where(AuditLog.action == "module_token")).all()
    db.close()
    assert len(rows) == 1
    text = " ".join([rows[0].actor, rows[0].target, rows[0].metadata_masked])
    assert EMAIL not in text and CPF not in text and FP not in text
    assert "analise_numerica" in text


def test_denied_attempt_is_audited_too(client, ctx):
    client.post("/license/module-token", json=_req(ctx["token"]))
    db = SessionLocal()
    rows = db.scalars(select(AuditLog).where(AuditLog.action == "module_token_denied")).all()
    db.close()
    assert len(rows) == 1 and "MODULE_NOT_LICENSED" in rows[0].metadata_masked


def test_login_and_heartbeat_contracts_are_unchanged(client, ctx):
    assert set(ctx["login"]) == {"license_token", "expires_at", "license_id", "user_id", "must_change_password", "dll_key",
                                 "vm_allow_token", "ok", "server_pubkey_id"} | (set(ctx["login"]) & {"status"}), sorted(ctx["login"])
    assert "modules" not in ctx["login"] and "entitlement_token" not in ctx["login"]
    hb = client.post("/license/heartbeat", json={"license_token": ctx["token"], "fingerprint": FP, "integrity": dict(INTEG)})
    assert hb.status_code == 200 and "modules" not in hb.json() and "entitlement_token" not in hb.json()


def test_module_column_has_a_migration_and_a_safe_default():
    from app.main import _NEW_COLUMNS
    names = [n for n, _ in _NEW_COLUMNS["licenses"]]
    assert "modules" in names
    db = SessionLocal()
    p = create_user_with_license(db, "outro@exemplo.com", PW, "11144477735")
    db.commit()
    assert db.scalars(select(License)).first().modules == ""
    db.close()


# ---------------- painel admin ----------------
def _admin_headers(client):
    db = SessionLocal()
    p = create_user_with_license(db, ADMIN, APW, ACPF, is_admin=True, enroll_2fa=True)
    db.commit()
    secret = p.totp_secret
    db.close()
    r = client.post("/admin/auth/login", json={"email": ADMIN, "password": APW, "cpf": ACPF, "totp": totp.code_at(secret)})
    assert r.status_code == 200, r.text
    return {"Authorization": f"Bearer {r.json()['admin_token']}"}


def test_admin_grants_and_revokes_the_module_with_audit(client, ctx):
    h = _admin_headers(client)
    lid = ctx["login"]["license_id"]
    r = client.patch(f"/admin/licenses/{lid}", json={"modules": ["analise_numerica"], "reason": "venda"}, headers=h)
    assert r.status_code == 200 and r.json()["modules"] == ["analise_numerica"]
    assert client.post("/license/module-token", json=_req(ctx["token"])).status_code == 200
    r = client.patch(f"/admin/licenses/{lid}", json={"modules": []}, headers=h)
    assert r.json()["modules"] == []
    assert client.post("/license/module-token", json=_req(ctx["token"])).status_code == 403
    db = SessionLocal()
    n = len(db.scalars(select(AuditLog).where(AuditLog.action == "update_license_modules")).all())
    db.close()
    assert n == 2


def test_admin_rejects_unknown_module_names_and_requires_admin(client, ctx):
    h = _admin_headers(client)
    lid = ctx["login"]["license_id"]
    assert client.patch(f"/admin/licenses/{lid}", json={"modules": ["qualquer"]}, headers=h).status_code == 422
    assert client.patch(f"/admin/licenses/{lid}", json={"modules": ["analise_numerica"]},
                        headers={"Authorization": f"Bearer {ctx['token']}"}).status_code in (401, 403)
    assert client.patch(f"/admin/licenses/{lid}", json={"modules": ["analise_numerica"]}).status_code in (401, 403)


def test_admin_listing_and_creation_show_the_modules(client, ctx):
    h = _admin_headers(client)
    r = client.post("/admin/licenses", json={"email": EMAIL, "days": 30, "modules": ["analise_numerica"]}, headers=h)
    assert r.status_code == 200 and r.json()["modules"] == ["analise_numerica"]
    lst = client.get("/admin/licenses", headers=h).json()
    assert any(x["modules"] == ["analise_numerica"] for x in lst)
    assert any(x["modules"] == [] for x in lst)


def test_signed_with_the_module_domain_but_wrong_typ_is_refused():
    now = int(time.time())
    for typ in ("license", "admin", "", None):
        raw = json.dumps({"typ": typ, "exp": now + 600, "mod": ["analise_numerica"]}, separators=(",", ":"), sort_keys=True).encode()
        token = crypto._b64e(raw) + "." + crypto.sign_blob(raw, crypto.DOM_MODULE_TOKEN)
        assert crypto.verify_module_token(token) is None, typ


def test_manifest_covers_the_module_host_so_a_swap_is_detected(tmp_path):
    """O cbfem_host.exe vai em cbfem/ dentro da pasta de release; o manifesto assinado o cobre como qualquer outro arquivo."""
    from app import manifest as mf
    (tmp_path / "cbfem").mkdir()
    (tmp_path / "Structura.exe").write_bytes(b"MZ-app")
    (tmp_path / "cbfem" / "cbfem_host.exe").write_bytes(b"host-v1")
    m1 = mf.build_from_dir(str(tmp_path), 1, "Structura.exe", [])
    assert "cbfem/cbfem_host.exe" in m1.files
    (tmp_path / "cbfem" / "cbfem_host.exe").write_bytes(b"host-adulterado")
    m2 = mf.build_from_dir(str(tmp_path), 1, "Structura.exe", [])
    assert m2.files["cbfem/cbfem_host.exe"] != m1.files["cbfem/cbfem_host.exe"] and m2.root != m1.root
    # a Demonstrativa nao tem o arquivo: o manifesto dela nao o lista
    (tmp_path / "cbfem" / "cbfem_host.exe").unlink()
    (tmp_path / "cbfem").rmdir()
    assert "cbfem/cbfem_host.exe" not in mf.build_from_dir(str(tmp_path), 1, "Structura.exe", []).files


def _build_cpp_verifier(tmp_path):
    import shutil
    import subprocess
    from pathlib import Path
    gxx, gcc = shutil.which("g++"), shutil.which("gcc")
    if not gxx or not gcc:
        pytest.skip("g++/gcc indisponivel")
    client = Path(__file__).resolve().parents[2] / "client"
    obj = tmp_path / "tweetnacl.o"
    r = subprocess.run([gcc, "-c", str(client / "tweetnacl.c"), "-o", str(obj)], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
    exe = tmp_path / "module_token_cli.exe"
    r = subprocess.run([gxx, "-std=c++17", "-I", str(client), str(client / "tests" / "module_token_cli.cpp"), str(client / "module_token.cpp"),
                        str(client / "ed25519_compact.cpp"), str(obj), "-o", str(exe)], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
    return exe


def test_cpp_verifier_accepts_what_the_server_issues_and_refuses_the_rest(client, ctx, tmp_path):
    """Contrato entre linguagens: o token real do servidor passa no verificador C++ e as violacoes tem o mesmo motivo."""
    import subprocess
    exe = _build_cpp_verifier(tmp_path)
    _grant("analise_numerica")
    ent = client.post("/license/module-token", json=_req(ctx["token"])).json()["entitlement_token"]
    pub = bytes(crypto._signing_key().verify_key).hex()

    def run(token, fp=FP, module="analise_numerica", key=pub):
        r = subprocess.run([str(exe), token, key, fp, module], capture_output=True, text=True)
        return r.returncode, r.stdout.strip()

    assert run(ent) == (0, "OK")
    assert run(ent, fp="b" * 64) == (1, "ENTITLEMENT_FINGERPRINT")
    assert run(ent, module="calculo") == (1, "ENTITLEMENT_MODULE")
    assert run(ctx["token"]) == (1, "ENTITLEMENT_SIGNATURE")            # token de licenca: dominio diferente
    other = bytes(crypto._signing_key().verify_key)
    flipped = bytearray(other)
    flipped[0] ^= 1
    assert run(ent, key=bytes(flipped).hex()) == (1, "ENTITLEMENT_SIGNATURE")
    expired, _ = crypto.issue_module_token({"lic": 1, "uid": 1, "mod": ["analise_numerica"],
                                            "fp": hashlib.sha256(FP.encode()).hexdigest(), "eng": "0.2"}, -5)
    assert run(expired) == (1, "ENTITLEMENT_EXPIRED")
