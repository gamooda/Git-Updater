import unittest
from unittest.mock import patch

from git_updater.auth import GitHubAuth


class GitHubDeviceLoginTests(unittest.TestCase):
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
