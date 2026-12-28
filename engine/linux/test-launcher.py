#!/usr/bin/env python3
"""Headless tests of native launcher settings and process arguments."""
import importlib.util
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("launcher", ROOT / "launch-rpi5.py")
launcher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(launcher)

class LauncherTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.folder = self.root / "Game data & saves"
        self.folder.mkdir()
        self.settings = dict(launcher.DEFAULTS, game_dir=str(self.folder))

    def test_baseline(self):
        args, env, remove = launcher.launch_spec(self.settings)
        self.assertEqual(args, [str(ROOT / "run-rpi5.sh"), str(self.folder)])
        self.assertEqual(env["LT_GLES"], "1")
        self.assertEqual(env["LT_GLES_CPU_SKIN"], "1")
        self.assertEqual(env["LT_GPUSKIN"], "0")
        self.assertEqual(env["LT_GPU_SCALE"], "0.75")
        self.assertNotIn("LT_MSAA", env)
        actual = launcher.child_environment(env, remove, {"LT_SOFTWARE": "1", "LANG": "pt_PT.UTF-8"})
        self.assertNotIn("LT_SOFTWARE", actual)
        self.assertEqual(actual["LANG"], "pt_PT.UTF-8")
        self.assertEqual(shlex.split(launcher.shell_preview(args, env, remove))[-1], str(self.folder))

    def test_software_and_optional_stage7(self):
        s=dict(self.settings, renderer="Software", cpu_skin=False, fullscreen=False,
               screen="800x600", aniso="4", msaa="2", trilinear=True)
        _, env, remove=launcher.launch_spec(s, optional_stage7=True)
        self.assertEqual(remove, [])
        self.assertEqual(env["LT_SOFTWARE"], "1")
        self.assertEqual(env["LT_GLES"], "0")
        self.assertEqual(env["LT_GLES_CPU_SKIN"], "0")
        self.assertEqual(env["LT_GPUSKIN"], "1")
        self.assertEqual(env["LT_FULLSCREEN"], "0")
        self.assertEqual(env["LT_ANISO"], "4")
        self.assertEqual(env["LT_MSAA"], "2")
        self.assertEqual(env["LT_NOTRILINEAR"], "0")

    def test_settings(self):
        path=self.root / "config" / "settings.json"
        launcher.save_settings(path,self.settings)
        self.assertEqual(launcher.load_settings(path),self.settings)
        self.assertEqual(list(path.parent.iterdir()),[path])
        with self.assertRaises(ValueError):
            launcher.save_settings(path,dict(self.settings,gpu_scale="2.0"))
        self.assertEqual(launcher.load_settings(path),self.settings)
        with self.assertRaises(ValueError):
            launcher.launch_spec(dict(self.settings,game_dir=str(self.root/"missing")))
        with self.assertRaises(ValueError):
            launcher.normalise(dict(self.settings,fullscreen="0"))

    def test_run_uses_runner_without_shell_expansion(self):
        # Exercise the real CLI against a harmless recording runner.
        import shutil
        script = self.root / "launch-rpi5.py"
        shutil.copyfile(ROOT / "launch-rpi5.py", script)
        runner = self.root / "run-rpi5.sh"
        runner.write_text('#!/bin/sh\nprintf "%s\\n" "$LT_GLES" "$LT_GLES_CPU_SKIN" "${LT_SOFTWARE-unset}" "$1"\n')
        runner.chmod(0o755)
        env=dict(os.environ,XDG_CONFIG_HOME=str(self.root/"empty_config"),
                 LT_SOFTWARE="1")
        proc=subprocess.run([sys.executable,str(script),"--run",str(self.folder)],
                            env=env,check=True,capture_output=True,text=True)
        self.assertEqual(proc.stdout.splitlines(),["1","1","unset",str(self.folder)])

    def test_headless_preview(self):
        env=dict(os.environ,XDG_CONFIG_HOME=str(self.root/"empty_config"))
        env.pop("DISPLAY",None)
        p=subprocess.run([sys.executable,str(ROOT/"launch-rpi5.py"),"--print-command",str(self.folder)],
                         env=env,check=True,capture_output=True,text=True)
        self.assertIn("LT_GLES_CPU_SKIN=1",p.stdout)
        self.assertEqual(shlex.split(p.stdout)[-1],str(self.folder))
        self.assertFalse((self.root/"empty_config").exists())

if __name__ == "__main__":
    unittest.main()
