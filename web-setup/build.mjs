import { build } from "esbuild";
import { mkdir, readFile, writeFile, copyFile, rm } from "node:fs/promises";
import { createHash } from "node:crypto";
import { fileURLToPath } from "node:url";
process.chdir(fileURLToPath(new URL(".", import.meta.url)));
const settingsOnly = process.argv[2] === "--settings-only";
const manifest = JSON.parse(await readFile("firmware.json"));
let image;
if (!settingsOnly) {
  image = await readFile(process.argv[2] || "../apps/unified-pet/build/unified_pet.bin");
  if (createHash("sha256").update(image).digest("hex") !== manifest.sha256)
    throw Error("Build does not match the pinned preview artifact");
}
await mkdir("dist",{recursive:true});
const portal = await readFile("../apps/unified-pet/main/setup.html","utf8");
const manager = portal.match(/function savedWifiManager\([\s\S]*?\n}\n(?=\/\* End shared saved-network controls)/);
if(!manager)throw Error("Missing shared saved Wi-Fi controls");
await build({absWorkingDir:process.cwd(),entryPoints:["app.js"],outfile:"dist/app.js",bundle:true,format:"esm",target:"chrome110",define:{PET_INSTALLER_AVAILABLE:JSON.stringify(!settingsOnly)},minify:true,banner:{js:manager[0]}});
const controls = portal.split("<script>",1)[0].match(/<details\b[^>]*>[\s\S]*?<\/details>/g);
if (!controls || !["saved-panel","bridge-setup","wake-switch"].every(id => controls.some(group => group.includes(`id="${id}"`))))
  throw new Error("Missing phone setup controls");
const scriptHash = createHash("sha256").update(await readFile("dist/app.js")).digest("hex");
let shell = (await readFile("index.html","utf8")).replace('src="app.js"', `src="app.js?v=${scriptHash}"`);
const mode = settingsOnly ? "settings" : "installer";
shell = shell.replace(/<!-- (settings|installer) only -->([\s\S]*?)<!-- end only -->/g,
  (_, section, markup) => section === mode ? markup : "");
await writeFile("dist/index.html", shell.replace("<!-- phone settings -->", () => controls.join("\n")));
for (const file of ["style.css","pet.png"]) await copyFile(file,"dist/"+file);
if (settingsOnly) await rm("dist/firmware.bin", {force:true});
else await writeFile("dist/firmware.bin",image);
const licenses = ["../LICENSE",...(settingsOnly ? [] : ["firmware-notices.txt"]),"node_modules/esptool-js/LICENSE","node_modules/@noble/hashes/LICENSE",
  "node_modules/esp-flasher-stub/LICENSE-APACHE","node_modules/esp-flasher-stub/LICENSE-MIT",
  "node_modules/pako/LICENSE","node_modules/atob-lite/LICENSE.md"];
const notices = [];
for (const file of licenses) notices.push(file+"\n"+await readFile(file,"utf8"));
await writeFile("dist/notices.txt",notices.join("\n\n"));
