import { ESPLoader, Transport } from "esptool-js/src/index.ts";
import { md5 } from "@noble/hashes/legacy";
import { bytesToHex } from "@noble/hashes/utils";
import manifest from "./firmware.json";

const APP = 0x10000, SIZE = 0x1000000, CAP = 0xe00000;
const tableDigest = "5a349f86ef3dc2e5421cfc191e2f70030b67eff9eb81fad7b1d0219e57657302";
const releasedDigests = new Set([
  "7193449b3f53d77a6ddf28fb55edc0d6a7e0cdba13fd9158cfd036c7e898daeb",
  "337b6ff93d67527f675f0d2ac1e88b7f3660e819ad30ca3dcbfcc94bde9ff4a4",
  "788ebaa69e73f0f9a837663d982aef9649ff1efa12262641e0d620088d8d91b0",
  "e8aacfd4dabdbbcc4f78f95a3593cca1207e76f829d0f8133028eea534e01168"
]);
const checksum = bytes => bytesToHex(md5(bytes));
export const sha = async bytes => bytesToHex(new Uint8Array(await crypto.subtle.digest("SHA-256", bytes)));
function requireCheck(ok, message) { if (!ok) throw new Error(message); }

export async function checkImage(bytes, revision, installed = false) {
  const data = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const text = (start, size) => new TextDecoder().decode(bytes.subarray(start, start + size)).replace(/\0+$/, "");
  requireCheck(bytes.length >= 256 && bytes[0] === 0xe9 && bytes[1] > 0 && bytes[1] <= 16 &&
    bytes[23] === 1 && data.getUint16(12, true) === 9 && data.getUint32(32, true) === 0xabcd5432 &&
    text(80, 32) === "unified_pet", "The selected board or image does not contain Pocket firmware.");
  const low = data.getUint16(15, true), high = data.getUint16(17, true);
  const compatible = high === 0 || (high === 65535 && !low && bytes[14]) ?
    Math.floor(revision / 100) >= bytes[14] : revision >= low && revision <= high;
  requireCheck(compatible, "Unsupported ESP32-S3 chip revision.");
  let cursor = 24;
  for (let i = 0; i < bytes[1]; i++) {
    requireCheck(cursor + 8 <= bytes.length, "Incomplete ESP segment header.");
    cursor += 8 + data.getUint32(cursor + 4, true);
  }
  const end = Math.ceil((cursor + 1) / 16) * 16 + 32;
  requireCheck(end <= CAP && (installed ? end <= bytes.length : end === bytes.length), "Unexpected application length.");
  const digest = await sha(bytes.subarray(0, end));
  requireCheck(digest === manifest.sha256 || (installed && releasedDigests.has(digest)), "Unrecognized firmware digest. No update is available for this image.");
  return { version: text(48, 32), digest };
}
export async function restartPet(transport) {
  const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));
  await transport.setSignals(false, true);
  await sleep(150);
  transport.flushInput();
  await transport.setSignals(false, false);
  const deadline = Date.now() + 12000;
  const decoder = new TextDecoder();
  let tail = "";
  while (Date.now() < deadline) {
    const bytes = transport.peek();
    if (bytes.length) {
      const text = tail + decoder.decode(bytes, {stream:true});
      transport.flushInput();
      if (/I \(\d+\) pet: UI ready[;.]/.test(text.replace(/\x1b\[[0-9;]*m/g, ""))) return;
      tail = text.slice(-150);
    }
    await sleep(100);
  }
  throw Error("Reset sent, but the pet did not confirm that its screen is ready.");
}
// While doing the ROM's many short reads, wake on actual USB delivery instead
// of polling a browser timer per command. The pinned Transport has one reader
// and calls appendArray synchronously when it adds incoming Web Serial bytes.
export class PetTransport extends Transport {
  appendArray(left, right) {
    const result = super.appendArray(left, right);
    this.notifyArrival?.(result);
    return result;
  }
  async read(timeout) {
    const complete = bytes => bytes[0] === 0xc0 && bytes.indexOf(0xc0, 1) >= 1;
    if (this.romRead && !complete(this.peek())) {
      try {
        await new Promise((resolve, reject) => {
          this.arrivalTimer = setTimeout(() => reject(Error("Incomplete ROM response.")), timeout);
          this.notifyArrival = bytes => { if (complete(bytes)) resolve(); };
        });
      } finally {
        clearTimeout(this.arrivalTimer);
        this.notifyArrival = null;
      }
    }
    return super.read(timeout);
  }
}

export async function openUpdater(port) {
  const transport = new PetTransport(port, false);
  const terminal = { clean() {}, writeLine() {}, write() {} };
  const loader = new ESPLoader({ transport, terminal, baudrate: 115200, romBaudrate: 115200,
    serialOptions: {bufferSize: 64 * 1024} });
  try {
    await loader.detectChip("default_reset");
    const security = await loader.getSecurityInfo();
    requireCheck(loader.chip.CHIP_NAME === "ESP32-S3" && security.chipId === 9 &&
      !security.parsedFlags.SECURE_BOOT_EN && !security.parsedFlags.SECURE_DOWNLOAD_ENABLE &&
      security.flashCryptCnt === 0,
      "This updater requires an unencrypted 16 MB ESP32-S3 Pocket Pet.");
    await loader.chip.postConnect(loader);
    requireCheck(!loader.IS_STUB && !loader.syncStubDetected, "Restart the pet to connect to its ROM loader.");
    // ESP32-S3 ROM SPI_ATTACH takes an extra four reserved bytes.
    await loader.checkCommand("attach SPI flash", loader.ESP_SPI_ATTACH, new Uint8Array(8));
    loader.FLASH_WRITE_SIZE = 0x400;
    requireCheck(await loader.detectFlashSize() === "16MB", "Expected a 16 MB Pocket Pet.");
    // Configure the ROM loader for the whole detected flash, including addresses
    // above the default size. This command never writes the flash itself.
    const geometry = new DataView(new ArrayBuffer(24));
    [0, SIZE, 65536, 4096, 256, 0xffff].forEach((word, i) => geometry.setUint32(i * 4, word, true));
    await loader.checkCommand("set flash geometry", 0x0b, new Uint8Array(geometry.buffer));
    const revision = 100 * await loader.chip.getMajorChipVersion(loader) + await loader.chip.getMinorChipVersion(loader);
    return { loader, revision, mac: await loader.chip.readMac(loader), transport };
  } catch (e) { try { await restartPet(transport); } catch {} await transport.disconnect().catch(() => {}); throw e; }
}
// ESP_READ_FLASH_SLOW (0x0e) is the S3 ROM's addressed, read-only command.
// It always returns a 64-byte buffer and status, even for a shorter tail.
async function readRomRange(loader, address, bytes) {
  const request = new DataView(new ArrayBuffer(8));
  for (let offset = 0; offset < bytes.length; offset += 64) {
    const length = Math.min(64, bytes.length - offset);
    request.setUint32(0, address + offset, true);
    request.setUint32(4, length, true);
    for (let attempt = 1; ; attempt++) {
      try {
        const packet = await loader.checkCommand("read ROM flash", 0x0e, new Uint8Array(request.buffer), 0, 64, 1200);
        requireCheck(packet.length === 64, "Incomplete ROM read.");
        bytes.set(packet.subarray(0, length), offset);
        break;
      } catch (error) {
        if (attempt === 3) throw error;
        await loader.transport.drainInput();
      }
    }
  }
}
async function readChecked(loader, address, size, progress) {
  const output = new Uint8Array(size);
  let verified = 0;
  loader.transport.romRead = true;
  try {
    while (verified < size) {
      const block = output.subarray(verified, Math.min(verified + 65536, size));
      const start = address + verified;
      const expected = (await loader.flashMd5sum(start, block.length)).toLowerCase();
      for (let attempt = 1; ; attempt++) {
        await readRomRange(loader, start, block);
        if (checksum(block) === expected) break;
        requireCheck(attempt < 2, "ROM read disagrees with the device checksum.");
      }
      verified += block.length;
      progress(verified / size);
    }
    return output;
  } catch (error) {
    output.fill(0);
    throw new Error(`USB read stopped after ${verified} verified bytes of ${size}. ${error.message}`);
  } finally {
    loader.transport.romRead = false;
  }
}
export async function prepareUpdate(device, handle, progress) {
  requireCheck((await handle.getFile()).size === 0, "Choose a new empty backup file.");
  const { loader, revision } = device;
  const response = await fetch("./firmware.bin", {cache:"no-store"});
  requireCheck(response.ok, "Firmware download failed.");
  const candidate = new Uint8Array(await response.arrayBuffer());
  await checkImage(candidate, revision);
  const backup = await readChecked(loader, 0, SIZE, progress);
  try {
    requireCheck(await sha(backup.subarray(0x8000, 0x8c00)) === tableDigest, "The partition layout does not match this board.");
    const installed = await checkImage(backup.subarray(APP, APP + CAP), revision, true);
    const original = checksum(backup);
    requireCheck((await loader.flashMd5sum(0, SIZE)).toLowerCase() === original,
      "Full backup does not match the device checksum.");
    const digest = await sha(backup);
    const file = await handle.createWritable();
    try { await file.write(backup); await file.close(); } catch (e) { await file.abort().catch(() => {}); throw e; }
    requireCheck(await sha(await (await handle.getFile()).arrayBuffer()) === digest, "Saved backup failed SHA-256 readback.");
    const end = APP + Math.ceil(candidate.length / 4096) * 4096;
    return { candidate, installed, end, before: checksum(backup.subarray(0, APP)), after: checksum(backup.subarray(end)),
      original, mac: device.mac, current: installed.digest === manifest.sha256 };
  } finally { backup.fill(0); }
}
export async function writeUpdate(device, plan, progress, onVerify = () => {}) {
  const { loader } = device;
  requireCheck(!plan.used && !plan.current && await loader.chip.readMac(loader) === plan.mac, "Reconnect and make a fresh backup.");
  plan.used = true;
  const flashHash = async (start, length) => (await loader.flashMd5sum(start, length)).toLowerCase();
  requireCheck(await flashHash(0, SIZE) === plan.original, "Flash changed after backup. Reconnect and back up again.");
  loader.WRITE_BLOCK_ATTEMPTS = 1;
  await loader.writeFlash({ fileArray: [{ address: APP, data: plan.candidate }], flashSize:"keep",
    flashMode:"keep", flashFreq:"keep", eraseAll:false, compress:true,
    reportProgress: (_index, done, total) => progress(done / total) });
  onVerify();
  requireCheck(await sha(await readChecked(loader, APP, plan.candidate.length, progress)) === manifest.sha256 &&
    await flashHash(0, APP) === plan.before && await flashHash(plan.end, SIZE - plan.end) === plan.after,
    "Verification failed. Keep your backup and use the project recovery instructions.");
}
