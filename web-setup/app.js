import { SettingsPort } from "./port.js";
import { chooseDevice, readIdentity } from "./device-picker.js";
import { openUpdater, prepareUpdate, restartPet, writeUpdate } from "./flash.js";
const $ = id => document.getElementById(id);
const tabs = [...document.querySelectorAll("nav button")];
const viewFromHash = () => ({"#firmware":"update", "#usb":"usb"})[location.hash] || "phone";
let settings, updater, plan, busy = false, view = viewFromHash();
const usbAvailable = !!navigator.serial && window.isSecureContext;
let confirmed = false, installStep = 0, joinWatch, pollTimer, latestStatus;
function render() {
  for (const tab of tabs) {
    tab.disabled = busy || (!!settings && tab.dataset.view !== "usb") || (!!updater && tab.dataset.view !== "update");
    tab.setAttribute("aria-pressed", String(tab.dataset.view === view));
    $(tab.dataset.view).hidden = tab.dataset.view !== view;
  }
  $("connect").disabled = !usbAvailable || busy || !!settings;
  $("pair").disabled = busy || confirmed;
  $("pairLabel").hidden = confirmed;
  $("showPairLabel").hidden = confirmed;
  $("showPair").disabled = busy || confirmed;
  $("pairing").hidden = !!settings;
  $("identity").hidden = !settings;
  $("identityTitle").textContent = confirmed ? "Connected pet" : "Is this your pet?";
  $("usePet").hidden = confirmed;
  $("usePet").disabled = busy;
  $("settings").disabled = busy || !confirmed;
  $("settings").hidden = !confirmed;
  for (const [i, step] of [...$("updateSteps").children].entries()) {
    if (i === installStep) step.setAttribute("aria-current","step");
    else step.removeAttribute("aria-current");
  }
  $("disconnect").disabled = busy;
  $("disconnect").hidden = !settings;
  $("identify").disabled = !usbAvailable || !window.showSaveFilePicker || busy || !!updater || !$("v2").checked;
  $("v2").disabled = busy || !!updater;
  $("backup").disabled = busy || !updater || !!plan;
  $("flash").disabled = busy || !plan || plan.used || plan.current;
  $("restart").textContent = plan?.used ? "Disconnect without restarting" : "Restart and disconnect";
  $("restart").hidden = !updater; $("restart").disabled = busy;
}
window.addEventListener("hashchange", () => {
  if (busy || settings || updater) {
    history.replaceState(null, "", view === "update" ? "#firmware" : "#" + view);
    return;
  }
  view = viewFromHash();
  render();
});
for (const tab of tabs) tab.onclick = () => { view = tab.dataset.view; history.replaceState(null,"",view === "update" ? "#firmware" : "#"+view); render(); };
$("v2").onchange = render;
async function action(status, fn) {
  if (busy) return;
  busy = true; render();
  try { await fn(); }
  catch (error) { $(status).textContent = error.name === "AbortError" || error.name === "NotFoundError" ? "Operation cancelled." : error.message; }
  finally { busy = false; render(); }
}
const query = (op, data) => settings.request($("pair").value, op, data);
const form = id => $(id).elements;
const renderSavedWifi=savedWifiManager($,async (actionName,ssid)=>{
  if(busy || !confirmed)throw Error("USB setup is busy. Try again shortly.");
  busy=true;render();
  try {
    const before=await query("status");
    const reply=await query("save",{action:actionName,ssid});
    if(reply[actionName==="wifi_forget"?"removed":"joining"]!==true)throw Error("Request unconfirmed. Refresh connection status.");
    if(actionName==="wifi_select"){
      stopWatchingJoin();
      $("wifiResult").hidden=false;
      $("wifiResult").textContent="Waiting for the pet to join "+ssid+".";
      joinWatch={ssid,generation:before.configure_generation,until:Date.now()+115000};
      scheduleJoinCheck(settings);
    }
    showStatus(await query("status"));
  } finally {busy=false;render();}
});
function showStatus(s) {
  latestStatus = s;
  renderSavedWifi(s);
  $("wifiScan").hidden = s.wifi_scan_supported !== true;
  $("networkLabel").textContent = "Wi-Fi";
  $("petVersion").textContent = s.firmware_version;
  $("petNetwork").textContent = s.connected ? (s.ssid || "Connected") : "Offline";
  $("wake-switch").closest("details").hidden = typeof s.wake_trained !== "boolean";
  $("wake-switch").disabled = !s.wake_trained;
  $("wake-switch").textContent = s.wake_enabled ? "Disable wake phrase" : "Enable saved phrase";
  $("tailscale-note").textContent = s.tailscale_key_saved ? "Key saved on this pet." : "No key saved.";
  $("usbStatus").textContent = s.message || "Paired with the selected pet.";
  if (joinWatch && s.configure_generation > joinWatch.generation && !s.joining &&
      s.connected && s.settings_saved && s.ssid === joinWatch.ssid) {
    $("wifiResult").textContent = "Connected to " + s.ssid + ". Wi-Fi settings saved on the pet.";
    stopWatchingJoin();
  }
}
function stopWatchingJoin() {
  clearTimeout(pollTimer);
  joinWatch = null;
}
function scheduleJoinCheck(target) {
  pollTimer = setTimeout(async () => {
    if (settings !== target || !joinWatch) return;
    if (Date.now() >= joinWatch.until) {
      $("wifiResult").textContent = "Wi-Fi save unconfirmed. Refresh connection status to check.";
      clearTimeout(pollTimer);
      return;
    }
    if (!busy) {
      await action("usbStatus", async () => {
        const status = await query("status");
        if (settings === target) showStatus(status);
      });
    }
    if (settings === target && joinWatch) scheduleJoinCheck(target);
  }, 2000);
}
function maskSetupPassword() {
  $("showPair").checked = false;
  $("pair").type = "password";
}
$("showPair").onchange = () => { $("pair").type = $("showPair").checked ? "text" : "password"; };
async function closeSettings() {
  const old = settings; settings = null; confirmed = false; latestStatus = null;
  stopWatchingJoin();
  $("saved-note").textContent="";
  maskSetupPassword();
  $("pair").value = "";
  $("wifiResult").hidden = true;
  $("networks").replaceChildren(new Option("Enter a network name",""));
  for (const id of ["wifi","bridge-setup","unified-setup","tailscale-setup"]) $(id).reset();
  for (const id of ["wake-feedback","bridge-notice","unified-notice","tailscale-notice","wifiResult","petVersion","petNetwork"]) $(id).textContent = "";
  await old?.close();
}
$("connect").onclick = () => action("usbStatus", async () => {
  const selected = await chooseDevice();
  const device = new SettingsPort(selected.port);
  try {
    await device.open();
    if (selected.identity && (await readIdentity(device)).mac !== selected.identity.mac)
      throw Error("The selected pet changed. Choose again.");
    settings = device;
    $("networkLabel").textContent = "Setup network";
    $("petVersion").textContent = selected.identity?.firmware_version || "Check after pairing";
    $("petNetwork").textContent = selected.identity?.setup_name || "Cable matched";
    $("usbStatus").textContent = "Open Settings → Phone setup on this pet and enter its displayed password.";
  } catch (e) { await device.close().catch(() => {}); throw e; }
});
$("pairForm").onsubmit = event => {
  event.preventDefault();
  if (!settings || confirmed || busy) return;
  maskSetupPassword();
  action("usbStatus", async () => {
    $("usbStatus").textContent = "Checking the setup password with the pet…";
    const device = settings;
    const s = await query("status");
    if (!settings || device !== settings || typeof s.firmware_version !== "string" || typeof s.settings_saved !== "boolean")
      throw new Error("Unrecognized Pocket Pet setup response.");
    confirmed = true;
    $("wifiPassHint").textContent = typeof s.saved_ssid === "string" ? "Leave blank to keep the password for "+s.saved_ssid+"." : "Enter the password for a secured network.";
    form("wifi").ssid.value = s.saved_ssid || s.ssid || "";
    $("bridge-ip").value = s.bridge_ip || ""; $("bridge-fqdn").value = s.bridge_fqdn || "";
    $("bridge-port").value = s.bridge_port || 9443; $("bridge-enabled").checked = !!s.bridge_enabled;
    $("unified-host").value = s.unified_host || ""; $("unified-port").value = s.unified_port || 8941;
    showStatus(s);
  });
};
$("disconnect").onclick = () => action("usbStatus", async () => { await closeSettings(); $("usbStatus").textContent="Disconnected"; });
$("refresh").onclick = () => action("usbStatus", async () => showStatus(await query("status")));
$("wake-switch").onclick = () => action("wake-feedback",async () => {
  const enabled = !latestStatus.wake_enabled;
  const result = await query("save",{action:"wake_phrase",enabled});
  if (result.wake_enabled !== enabled) throw new Error("Wake setting unconfirmed. Refresh before retrying.");
  showStatus(await query("status")); $("wake-feedback").textContent = enabled ? "Wake phrase enabled." : "Wake phrase disabled.";
});
$("scan").onclick = () => action("usbStatus", async () => {
  const rows = await query("networks");
  if (!Array.isArray(rows)) throw new Error("Unable to read nearby networks.");
  const options = [new Option("Enter a network name","")];
  for (const row of rows) {
    if (typeof row.ssid !== "string" || !row.ssid) continue;
    const option = new Option(row.ssid + (row.enterprise ? " · enterprise" : row.open ? " · open" : ""), row.ssid);
    option.disabled = row.enterprise === true;
    options.push(option);
  }
  $("networks").replaceChildren(...options);
  $("usbStatus").textContent = options.length > 1 ? "Choose a network or enter its name." : "No networks found. Enter the network name manually.";
});
$("networks").onchange = () => {
  form("wifi").ssid.value = $("networks").value;
  form("wifi").password.value = "";
  if (!$("networks").value) form("wifi").ssid.focus();
};
$("wifi").onsubmit = event => {
  event.preventDefault();
  action("wifiResult", async () => {
    stopWatchingJoin();
    $("wifiResult").hidden = false;
    const f = form("wifi");
    const before = await query("status");
    const body = {ssid:f.ssid.value,password:f.password.value,key:f.key.value};
    await query("save",body);
    f.password.value = ""; f.key.value = "";
    $("wifiResult").textContent = "Wi-Fi join requested. Waiting for the pet to confirm.";
    joinWatch = {ssid:body.ssid,generation:before.configure_generation,until:Date.now()+115000};
    scheduleJoinCheck(settings);
  });
};
const saves = {
  bridge: () => [{action:"bridge_gateway", ip:$("bridge-ip").value, fqdn:$("bridge-fqdn").value,
    port:Number($("bridge-port").value), enabled:$("bridge-enabled").checked,
    token:$("bridge-token").value, clear_token:$("bridge-clear-token").checked}, "bridge_saved", "Gateway settings saved."],
  unified: () => [{action:"unified_target", host:$("unified-host").value, port:Number($("unified-port").value)}, "unified_target_saved", "Unified peer saved."],
  tailscale: () => [{action:"tailscale_key", tailscale_auth_key:$("tailscale-key").value}, "tailscale_key_saved", "Tailscale key settings confirmed."]
};
for (const [id, payload] of Object.entries(saves)) {
  $("save-"+id).disabled = false;
  $(id+"-setup").onsubmit = event => {
    event.preventDefault();
    const [body, flag, message] = payload();
    action(id+"-notice", async () => {
      const reply = await query("save", body);
      if (reply[flag] !== true && !(id === "tailscale" && !body.tailscale_auth_key && reply[flag] === false))
        throw new Error("The pet did not confirm this save. Check the settings before retrying.");
      for (const input of $(id+"-setup").querySelectorAll('input[type="password"]')) input.value="";
      if (id === "bridge") $("bridge-clear-token").checked = false;
      if (id === "tailscale") $("tailscale-note").textContent = reply[flag] ? "Key saved on this pet." : "No key saved.";
      $(id+"-notice").textContent = message;
    });
  };
}
const progress = fraction => { $("progress").hidden=false; $("progress").value=fraction; };
async function disconnectUpdater(reboot) {
  const device = updater; updater = null; plan = null;
  if (!device) return;
  try { if (reboot) await restartPet(device.transport); }
  finally { await device.transport.disconnect(); }
}
$("identify").onclick = () => action("flashStatus", async () => {
  installStep = 0;
  const selected = await chooseDevice();
  updater = await openUpdater(selected.port);
  if (selected.identity && updater.mac.toLowerCase() !== selected.identity.mac) {
    await disconnectUpdater(true);
    throw Error("The loader belongs to a different pet. Choose the device again.");
  }
  installStep = 1;
  $("flashStatus").textContent="Connected to ESP32-S3 " + updater.mac + ". Choose a new local file for the 16 MB backup.";
});
$("backup").onclick = () => action("flashStatus", async () => {
  try {
    const handle = await showSaveFilePicker({suggestedName:"pocket-pet-" + updater.mac.replaceAll(":","") + "-" + Date.now() + ".bin"});
    $("flashStatus").textContent="Reading all 16 MiB and verifying the saved backup. Keep the USB cable connected.";
    plan = await prepareUpdate(updater, handle, progress);
  } catch (error) {
    installStep = 0;
    $("progress").hidden = true;
    if (!updater) throw error;
    try { await disconnectUpdater(true); }
    catch { throw Error(error.message + " Boot could not be confirmed. Unplug and reconnect the pet to run its saved firmware."); }
    throw Error(error.message + " The original firmware booted and reported its screen ready.");
  }
  if (plan.current) {
    await disconnectUpdater(true);
    installStep = -1;
    $("flashStatus").textContent="Backup verified. The preview is already installed and the pet restarted.";
  } else {
    installStep = 2;
    $("flashStatus").textContent="Backup verified. Installed " + plan.installed.version + ". Flash firmware is ready.";
  }
});
$("flash").onclick = () => action("flashStatus", async () => {
  $("flashStatus").textContent="Writing and verifying the application. Keep the cable connected.";
  try { await writeUpdate(updater,plan,progress, () => { installStep = 3; render(); $("flashStatus").textContent = "Checking the installed firmware and the preserved settings."; }); }
  catch (e) { if(plan)plan.used=true; throw new Error("Update not confirmed. Keep the backup. " + e.message); }
  await disconnectUpdater(true); installStep = -1;
  $("flashStatus").textContent="Application verified. Settings partitions matched the backup. The pet was restarted.";
});
$("restart").onclick = () => action("flashStatus", async () => {
  installStep = 0;
  const reboot = !plan?.used;
  await disconnectUpdater(reboot); $("flashStatus").textContent=reboot ? "Restarted and disconnected." : "Disconnected. Keep your backup for recovery."; $("progress").hidden=true;
});
navigator.serial?.addEventListener("disconnect", async event => {
  if (settings && event.target === settings.port) { await closeSettings(); $("usbStatus").textContent="USB disconnected. Reconnect to check saved settings."; }
  if (updater && event.target === updater.transport.device) { plan=null; installStep=0; await disconnectUpdater(false).catch(()=>{}); $("flashStatus").textContent="USB disconnected. Reconnect and verify before continuing."; }
  render();
});
if (!usbAvailable) {
  $("usbStatus").textContent="This browser does not offer Web Serial. Use phone setup or desktop Chrome or Edge.";
  $("flashStatus").textContent=$("usbStatus").textContent;
} else if (!window.showSaveFilePicker) $("flashStatus").textContent="Choose desktop Chrome or Edge with local file saving enabled.";
render();