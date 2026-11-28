import { SettingsPort, pickPet } from "./port.js";

const board = "pocket-pet-amoled-1.8-v2";
const compatible = port => {
  const {usbVendorId,usbProductId} = port.getInfo();
  return usbVendorId === 0x303a && usbProductId === 0x1001;
};

export async function readIdentity(device) {
  const info = await device.request("-","identify");
  if (info.board !== board || typeof info.setup_name !== "string" ||
      !/^Amplifier-Assistant-[0-9A-F]{4}-(Setup|[0-9a-fA-F]{4})$/.test(info.setup_name) ||
      !/^([a-f0-9]{2}:){5}[a-f0-9]{2}$/.test(info.mac) ||
      typeof info.firmware_version !== "string") throw Error("Unrecognized pet identity.");
  return info;
}

async function probe(port) {
  const device = new SettingsPort(port);
  try {
    await device.open();
    return await readIdentity(device);
  } catch { return null; }
  finally { await device.close().catch(() => {}); }
}

// Only user-granted, matching serial ports get a read-only identity request.
// Older firmware is identified by one explicit removal and one unique arrival.
export function chooseDevice() {
  const dialog = document.getElementById("deviceChooser");
  const message = document.getElementById("chooseMessage");
  const list = document.getElementById("foundPets");
  const browse = document.getElementById("browsePorts");
  let check, finished = false, revision = 0;
  list.replaceChildren(); browse.disabled = false; browse.hidden = false;
  message.textContent = "Looking for previously authorized pets…";
  dialog.showModal();
  return new Promise((resolve,reject) => {
    function finish(value) {
      if (finished) return;
      finished = true; revision++;
      navigator.serial.removeEventListener("connect",arrival);
      navigator.serial.removeEventListener("disconnect",departure);
      dialog.close();
      if (value) resolve(value);
      else reject(new DOMException("Cancelled","AbortError"));
    }
    function repeat() {
      revision++; check = null; list.replaceChildren(); browse.hidden = false; browse.disabled = false;
      message.textContent = "The connected ports changed. Choose the port again and unplug only the intended pet.";
    }
    function offer(port,identity) {
      const button = document.createElement("button");
      button.textContent = identity ? identity.setup_name+" · "+identity.firmware_version+" · "+identity.mac : "Use the reconnected pet";
      button.onclick = () => finish({port,identity});
      list.append(button);
    }
    function departure(event) {
      if (!check) { if (!finished) discover(); return; }
      if (check.stage === "remove" && check.port === event.target) {
        check.stage = "return";
        message.textContent = "Cable removed. Reconnect the same pet to the same socket.";
      } else repeat();
    }
    async function arrival(event) {
      if (!check) { if (!finished) discover(); return; }
      if (check.stage !== "return" || !compatible(event.target) || check.others.includes(event.target)) { repeat(); return; }
      const pending = check;
      pending.stage = "checking";
      const ports = await navigator.serial.getPorts().catch(() => []);
      if (finished || pending !== check) return;
      if (ports.length !== pending.others.length+1 || !ports.includes(event.target) ||
          !pending.others.every(port => ports.includes(port))) { repeat(); return; }
      pending.stage = "matched";
      message.textContent = "Cable matched. Keep this pet connected for the next step.";
      offer(event.target,null);
    }
    async function discover() {
      const ticket = ++revision;
      try {
        const ports = (await navigator.serial.getPorts()).filter(compatible);
        const ids = await Promise.all(ports.map(probe));
        if (finished || ticket !== revision) return;
        list.replaceChildren();
        ids.forEach((id,i) => { if (id) offer(ports[i],id); });
        message.textContent = ids.some(Boolean) ? "Match the setup Wi-Fi name shown on your pet, then choose it below." :
          "Choose a USB port to identify your pet. Older firmware uses a cable check.";
      } catch { if (!finished && ticket === revision) message.textContent = "Choose the pet’s USB port."; }
      finally { if (!finished && ticket === revision) browse.disabled = false; }
    }
    browse.onclick = async () => {
      const ticket = ++revision; browse.disabled = true; list.replaceChildren();
      try {
        const port = await pickPet();
        const identity = await probe(port);
        if (finished || ticket !== revision) return;
        if (identity) {
          message.textContent = "Match this name to the setup Wi-Fi name on the pet.";
          offer(port,identity);
        } else {
          const ports = await navigator.serial.getPorts();
          if (finished || ticket !== revision) return;
          if (!ports.includes(port)) { repeat(); return; }
          check = {stage:"remove",port,others:ports.filter(p => p !== port)};
          browse.hidden = true;
          message.textContent = "Unplug only the pet you want. Leave every other device connected and wait for the cable-removed message.";
        }
      } catch (e) { if (!finished && ticket === revision) message.textContent = e.name === "NotFoundError" ? "No port selected." : e.message; }
      finally { if (!finished && ticket === revision) browse.disabled = false; }
    };
    dialog.oncancel = event => {event.preventDefault();finish(null);};
    document.getElementById("cancelChooser").onclick = () => finish(null);
    navigator.serial.addEventListener("disconnect",departure);
    navigator.serial.addEventListener("connect",arrival);
    browse.disabled = true;
    discover();
  });
}
