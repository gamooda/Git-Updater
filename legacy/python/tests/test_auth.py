import unittest
from unittest.mock import patch

from git_updater.auth import GitHubAuth


class GitHubDeviceLoginTests(unittest.TestCase):
    def test_saved_auth_check_uses_short_timeout(self):
        auth = GitHubAuth()
        with patch.object(auth, "available", return_value=True):
            with patch.object(auth, "_run", return_value="Logged in to github.com") as run:
                self.assertTrue(auth.is_authenticated())
        run.assert_called_once_with(
            ["auth", "status", "--hostname", "github.com"],
            timeout=4,
        )

    def test_saved_auth_check_returns_false_on_timeout(self):
        import subprocess

        auth = GitHubAuth()
        with patch.object(auth, "available", return_value=True):
            with patch.object(auth, "_run", side_effect=subprocess.TimeoutExpired("gh", 4)):
                self.assertFalse(auth.is_authenticated())

    def test_device_login_uses_browser_without_clipboard_dependency(self):
        auth = GitHubAuth()
        with patch.object(auth, "executable", return_value="gh"):
            executable, arguments = auth.login_command()

        self.assertEqual(executable, "gh")
        self.assertIn("--web", arguments)
        self.assertIn("--clipboard=false", arguments)
        self.assertIn("--hostname", arguments)
        self.assertIn("github.com", arguments)
        self.assertIn("--git-protocol", arguments)
        self.assertIn("https", arguments)


if __name__ == "__main__":
    unittest.main()
