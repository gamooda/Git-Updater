import json
from urllib.error import HTTPError, URLError
from urllib.parse import quote
from urllib.request import Request, urlopen


class GitHubAPI:
    API_ROOT = "https://api.github.com"

    def __init__(self, token):
        if not token:
            raise ValueError("Не получен токен GitHub.")
        self.token = token

    def _request(self, url, binary=False, accept=None):
        request = Request(
            url,
            headers={
                "Authorization": f"Bearer {self.token}",
                "Accept": accept or "application/vnd.github+json",
                "X-GitHub-Api-Version": "2022-11-28",
                "User-Agent": "Git-Updater"
            }
        )

        try:
            with urlopen(request, timeout=45) as response:
                data = response.read()
                return data if binary else json.loads(data.decode("utf-8"))
        except HTTPError as error:
            try:
                payload = error.read().decode("utf-8", errors="replace")
                details = json.loads(payload).get("message", payload)
            except Exception:
                details = str(error)
            if error.code == 401:
                raise RuntimeError("GitHub отклонил авторизацию. Переподключи аккаунт.")
            if error.code == 403:
                raise RuntimeError(f"GitHub ограничил запрос или не выдал нужные права: {details}")
            if error.code == 404:
                raise RuntimeError("Репозиторий, ветка или файл не найдены либо нет доступа.")
            raise RuntimeError(f"Ошибка GitHub API ({error.code}): {details}")
        except URLError as error:
            raise RuntimeError(f"Не удалось подключиться к GitHub: {error.reason}")

    def current_user(self):
        return self._request(f"{self.API_ROOT}/user")

    def repositories(self):
        result = []
        page = 1

        while True:
            url = (
                f"{self.API_ROOT}/user/repos?per_page=100&page={page}"
                "&sort=updated&direction=desc&affiliation=owner,collaborator,organization_member"
            )
            batch = self._request(url)
            if not isinstance(batch, list) or not batch:
                break
            result.extend(batch)
            if len(batch) < 100:
                break
            page += 1

        return result

    def repository_tree(self, full_name, branch):
        encoded_branch = quote(branch, safe="")
        url = f"{self.API_ROOT}/repos/{full_name}/git/trees/{encoded_branch}?recursive=1"
        result = self._request(url)

        if result.get("truncated"):
            raise RuntimeError("Репозиторий слишком большой для одного запроса дерева. Выбери другой репозиторий.")

        return result.get("tree", [])

    def download_file(self, full_name, branch, path):
        encoded_branch = quote(branch, safe="")
        encoded_path = quote(path, safe="/")
        url = f"{self.API_ROOT}/repos/{full_name}/contents/{encoded_path}?ref={encoded_branch}"
        return self._request(url, binary=True, accept="application/vnd.github.raw+json")

    def avatar(self, url):
        request = Request(url, headers={"User-Agent": "Git-Updater"})
        try:
            with urlopen(request, timeout=20) as response:
                return response.read()
        except (HTTPError, URLError):
            return b""
