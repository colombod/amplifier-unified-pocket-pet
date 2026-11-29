"""Check the supported V2 build, storage boundary and absence of the device tunnel."""
import re
import unittest
from pathlib import Path

APP = Path(__file__).resolve().parents[1]
ROOT = APP.parents[1]


class ProjectIsolation(unittest.TestCase):
    def test_project_boundary(self):
        self.assertTrue((APP/"CMakeLists.txt").is_file(),"independent app absent")
        for app in (ROOT,APP):
            bodies="\n".join(p.read_text(encoding="utf-8") for p in (app/"main").glob("*.c"))
            self.assertEqual(len(re.findall(r"\bvoid\s+app_main\s*\(",bodies)),1)
            self.assertIn("REQUIRES", (app/"main/CMakeLists.txt").read_text(encoding="utf-8"))
            self.assertIn("pet_touch_calibration",(app/"main/CMakeLists.txt").read_text(encoding="utf-8"))
            for name in ("touch_calibration.c","touch_calibration.h","touch_alignment.h","tailnet_http.h"):
                self.assertFalse((app/"main"/name).exists(),name)
        for p in (APP/"main").rglob("*"):
            self.assertFalse(p.is_symlink(),str(p))
            if p.is_file():
                text=p.read_text(encoding="utf-8")
                self.assertNotRegex(text,r'(\.\./){2,}main/')
                for include in re.findall(r'#\s*include\s*["<]([^">]+)[">]',text):
                    target=(p.parent/include).resolve()
                    self.assertFalse(target.is_relative_to((ROOT/"main").resolve()),
                                     f"root-main import: {p}: {include}")
        self.assertEqual((APP/"partitions.csv").read_bytes(),(ROOT/"partitions.csv").read_bytes())
        self.assertEqual((APP/"dependencies.lock").read_bytes(),(ROOT/"dependencies.lock").read_bytes())
        # The app keeps every root default byte for byte and may append ONLY the
        # voice-transport TCP settings (tests/link_rig), nothing else.
        root_defaults=(ROOT/"sdkconfig.defaults").read_bytes()
        app_defaults=(APP/"sdkconfig.defaults").read_bytes()
        self.assertTrue(app_defaults.startswith(root_defaults),"root sdkconfig defaults changed or removed")
        added={line.split("=")[0] for line in app_defaults[len(root_defaults):].decode("utf-8").splitlines()
               if not line.startswith("#") and line.strip()}
        self.assertEqual(added,{"CONFIG_LWIP_TCP_SND_BUF_DEFAULT","CONFIG_LWIP_TCP_WND_DEFAULT",
                                "CONFIG_LWIP_TCP_RECVMBOX_SIZE"})
        project=(APP/"CMakeLists.txt").read_text(encoding="utf-8")
        self.assertIn("project(unified_pet)",project)
        self.assertIn("pet_touch_calibration",project)
        for dep in ("pet_tls","tailtiny","wireguard_lwip"):
            self.assertNotIn(dep,project)
            self.assertFalse((ROOT/"components"/dep).exists())
        exporter=(APP/"scripts/export_pet.py").read_text(encoding="utf-8")
        self.assertIn('REPO / "assets/source/amplifier-assistant.webp"',exporter)
        self.assertIn('ROOT / "assets/generated"',exporter)
        self.assertTrue((APP/"sdkconfig").is_file())
        self.assertIn('PET_TOUCH_STORE_NAMESPACE="unified_pet"',project)
        network=(APP/"main/network.c").read_text(encoding="utf-8")
        audio=(APP/"main/audio_test.c").read_text(encoding="utf-8")
        self.assertIn('pet_store_open(&storage,"pet_setup")',network)
        self.assertIn('pet_store_open(&volume_compat,"pet_audio")',audio)
        self.assertNotIn("nvs_open(",network)
        self.assertNotIn("nvs_open(",audio)
        self.assertNotIn("nvs_flash_erase",bodies)
        for line in network.splitlines():
            if re.search(r"\bnvs_(set_\w+|commit|erase_\w+)\(",line):
                self.assertIn("storage.own",line)


    def test_lan_only_binary(self):
        image = (APP / "build/unified_pet.bin").read_bytes()
        self.assertIn(b"LAN only", image)
        for retired in (b"tailnet start", b"tailnet gateway", b"tailscale_key",
                        b"ts_auth_key", b"unified_target", b"tailnet_spike"):
            self.assertNotIn(retired, image, retired)


if __name__ == "__main__":
    unittest.main()
