"""Cliente minimo do servico REST local do IDEA StatiCa 26.1 (Connection API 5.0).

SO PARA TESTE: nao entra no produto nem no instalador. Usa apenas a biblioteca padrao do Python.
Fala somente com localhost. Documentacao usada: a publica (developer.ideastatica.com) e o OpenAPI que o proprio
servico em execucao publica. Nada do IDEA e copiado para este repositorio: projetos, relatorios, JSON e malhas ficam
em D:\\Validacao_IDEA\\.
"""

# Adendo 16 (12/12/2026): o dono tem licenca do IDEA, mas ela NAO cobre a API. Nada abaixo e executado.
raise SystemExit("IDEA: a licenca nao cobre a API; o IDEA e executado so a mao pelo dono (Adendo 16)")
import json
import urllib.error
import urllib.parse
import urllib.request
import uuid

BASE = "http://localhost:5000"
API = BASE + "/api/5"


class IdeaError(RuntimeError):
    def __init__(self, status, body, url):
        super().__init__(f"HTTP {status} em {url}: {body[:600]}")
        self.status, self.body, self.url = status, body, url


class IdeaClient:
    def __init__(self, base=BASE):
        parts = urllib.parse.urlsplit(base)
        if parts.scheme != "http" or parts.hostname not in ("localhost", "127.0.0.1") or parts.username or parts.password:
            raise ValueError("so localhost")
        self.base = base
        self.api = base + "/api/5"
        self.client_id = None

    # ------------------------------------------------------------------ baixo nivel
    def _request(self, method, path, body=None, query=None, raw=False, timeout=3600, multipart=None):
        url = self.api + path
        if query:
            url += "?" + urllib.parse.urlencode(query, doseq=True)
        headers = {}
        data = None
        if self.client_id:
            headers["ClientId"] = self.client_id
        if multipart is not None:
            boundary = uuid.uuid4().hex
            name, filename, content = multipart
            data = (f"--{boundary}\r\nContent-Disposition: form-data; name=\"{name}\"; filename=\"{filename}\"\r\n"
                    "Content-Type: application/octet-stream\r\n\r\n").encode() + content + f"\r\n--{boundary}--\r\n".encode()
            headers["Content-Type"] = "multipart/form-data; boundary=" + boundary
        elif body is not None:
            data = json.dumps(body).encode()
            headers["Content-Type"] = "application/json"
        request = urllib.request.Request(url, data=data, method=method, headers=headers)
        try:
            with urllib.request.urlopen(request, timeout=timeout) as response:
                payload = response.read()
        except urllib.error.HTTPError as error:
            raise IdeaError(error.code, error.read().decode("utf-8", "replace"), url) from None
        if raw:
            return payload
        text = payload.decode("utf-8", "replace")
        if not text.strip():
            return None
        try:
            return json.loads(text)
        except ValueError:
            return text.strip().strip('"')

    def get(self, path, **kw):
        return self._request("GET", path, **kw)

    def post(self, path, body=None, **kw):
        return self._request("POST", path, body=body, **kw)

    def put(self, path, body=None, **kw):
        return self._request("PUT", path, body=body, **kw)

    def delete(self, path, **kw):
        return self._request("DELETE", path, **kw)

    # ------------------------------------------------------------------ servico e projeto
    def heartbeat(self):
        with urllib.request.urlopen(self.base + "/heartbeat", timeout=5) as response:
            return response.status == 200

    def connect(self):
        self.client_id = None
        self.client_id = str(self.get("/clients/connect-client"))
        return self.client_id

    def version(self):
        return self.get("/clients/idea-service-version")

    def create_project(self, data):
        return self.post("/projects", data)

    def import_iom(self, xml_bytes, name="model.xml"):
        return self._request("POST", "/projects/import-iom-file", multipart=("containerXmlFile", name, xml_bytes))

    def open_project(self, path):
        with open(path, "rb") as handle:
            return self._request("POST", "/projects/open", multipart=("ideaConFile", "model.ideaCon", handle.read()))

    def close(self, project_id):
        return self.get(f"/projects/{project_id}/close")

    def download(self, project_id, path):
        with open(path, "wb") as handle:
            handle.write(self.get(f"/projects/{project_id}/download", raw=True))

    # ------------------------------------------------------------------ calculo
    def calculate(self, project_id, connection_id, load_effect_ids=None):
        query = {"loadEffectIds": load_effect_ids} if load_effect_ids else None
        return self.post(f"/projects/{project_id}/connections/{connection_id}/calculate", query=query)

    def raw_results(self, project_id, connection_id, load_effect_ids=None):
        query = {"loadEffectIds": load_effect_ids} if load_effect_ids else None
        text = self.post(f"/projects/{project_id}/connections/{connection_id}/rawresults-text", query=query)
        return json.loads(text) if isinstance(text, str) else text

    def settings(self, project_id, search=None):
        return self.get(f"/projects/{project_id}/settings", query={"search": search} if search else None)

    def set_settings(self, project_id, values):
        return self.put(f"/projects/{project_id}/settings", values)
