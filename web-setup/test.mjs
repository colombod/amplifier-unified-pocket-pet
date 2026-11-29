import assert from "node:assert/strict";
import {readFile} from "node:fs/promises";
import {createServer} from "node:http";
import {build} from "esbuild";
import {chromium} from "playwright-core";
import {md5} from "@noble/hashes/legacy";
import {bytesToHex} from "@noble/hashes/utils";
import {fileURLToPath} from "node:url";
process.chdir(fileURLToPath(new URL(".",import.meta.url)));
const testBundle = (await build({stdin:{contents:'export * from "./flash.js"; export { ESPLoader } from "esptool-js/src/index.ts";',resolveDir:process.cwd()},
  bundle:true,format:"esm",write:false})).outputFiles[0].contents;
const allowed = new Set(["app.js","index.html","pet.png","style.css","firmware.bin","notices.txt"]);
const server = createServer(async (req,res)=>{
  const name=new URL(req.url,"http://localhost").pathname.slice(1)||"index.html";
  if (name==="tests.js") {res.setHeader("Content-Type","text/javascript"); return res.end(testBundle);}
  if (!allowed.has(name)) {res.writeHead(404);return res.end();}
  res.setHeader("Content-Type",({"js":"text/javascript","html":"text/html","css":"text/css","png":"image/png"})[name.split(".").pop()]||"application/octet-stream");
  res.end(await readFile("dist/"+name));
});
await new Promise(resolve=>server.listen(0,"127.0.0.1",resolve));
let browser;
async function testSetup() {
  browser=await chromium.launch({executablePath:process.env.CHROME_PATH||"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",headless:true});
  const page=await browser.newPage({viewport:{width:390,height:844}});
  const errors=[];page.on("pageerror",e=>errors.push(e.message));
  await page.addInitScript(()=>{
    let wake=false,ssid="pet Wi-Fi",generation=0,known=["pet Wi-Fi","Hotspot"];
    window.framesReceived=[];
    const makePort=(code,last) => {
      let controller;
      return {getInfo:()=>({usbVendorId:0x303a,usbProductId:0x1001}),async open(){
        this.readable=new ReadableStream({start(c){controller=c;}});
        this.writable=new WritableStream({write(data){
          const m=new TextDecoder().decode(data).trim().match(/^PS1 (\w+) (\S+) (\w+)(?: (.*))?$/);
          if(!m)return;
          const body=m[4]?JSON.parse(m[4]):null;
          window.framesReceived.push({code,op:m[3],body});
          const identity=m[3]==="identify" && m[2]==="-" && !window.legacy;
          const ok=identity || m[2]==="test-pet" && code==="CAFE";
          if (ok && body?.action==="wake_phrase") wake=body.enabled;
          if (ok && body?.action==="wifi_forget") known=known.filter(name=>name!==body.ssid);
          else if (ok && body?.ssid) {ssid=body.ssid;known=[ssid,...known.filter(name=>name!==ssid)];generation++;}
          const msg=identity?{board:"pocket-pet-amoled-1.8-v2",setup_name:"Amplifier-Assistant-"+code+"-Setup",mac:"22:33:44:55:66:"+last,firmware_version:"setup-test"}:
            m[3]==="status"?{firmware_version:"setup-test",ssid,saved_ssid:ssid,saved_networks:window.legacy?undefined:known,configure_generation:generation,connected:true,
              settings_saved:true,message:"Ready",wifi_scan_supported:!window.legacy,wake_trained:true,wake_enabled:wake}:
            m[3]==="networks"?[{ssid:"Café"},{ssid:"Office",enterprise:true}]:
            body?.action==="wifi_select"?{joining:true}:body?.action==="wifi_forget"?{removed:true}:
            body?.action==="wake_phrase"?{wake_enabled:wake}:
            body?.action==="bridge_gateway"?{bridge_saved:true,bridge_token_saved:true}:
            {};
          if(!window.dropReply)controller.enqueue(new TextEncoder().encode("\nPS1 "+m[1]+(ok?" OK "+JSON.stringify(msg):" ERR Pairing refused")+"\n"));
        }});
      },async close(){}};
    };
    const ports=[makePort("BEEF","01"),makePort("CAFE","02")],listeners=new Map();
    window.cable=(event,index)=>{for(const cb of listeners.get(event)||[])cb({target:ports[index]});};
    Object.defineProperty(navigator,"serial",{value:{requestPort:async()=>ports[1],getPorts:async()=>ports,
      addEventListener(k,fn){if(!listeners.has(k))listeners.set(k,new Set());listeners.get(k).add(fn);},
      removeEventListener(k,fn){listeners.get(k)?.delete(fn);}}});
  });
  await page.goto("http://127.0.0.1:"+server.address().port+"/");
  assert.match(await page.locator(".lead").innerText(), /same local network.*no away-from-home/i);
  assert.equal(await page.locator("#phone").isVisible(),true);
  assert.match(await page.locator("#phone").innerText(),/QR code/);
  assert.equal(await page.locator("#phone a").getAttribute("href"),"http://192.168.4.1/");
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  await page.getByRole("button",{name:"USB settings",exact:true}).click();
  await page.click("#connect");await page.getByRole("button",{name:/Amplifier-Assistant-CAFE/}).click();
  assert.equal(await page.locator("#settings").isVisible(),false);
  assert(await page.evaluate(()=>framesReceived.every(f=>f.op==="identify")));
  const reveal=page.getByRole("checkbox",{name:"Show password",exact:true});
  assert.equal(await page.locator("#pair").getAttribute("type"),"password");
  await page.fill("#pair","wrong-pin");
  await reveal.check();assert.equal(await page.locator("#pair").getAttribute("type"),"text");
  assert.equal(await page.inputValue("#pair"),"wrong-pin");
  await reveal.uncheck();assert.equal(await page.locator("#pair").getAttribute("type"),"password");
  await reveal.check();await page.locator("#pair").press("Enter");await page.waitForFunction(()=>document.querySelector("#usbStatus").textContent.includes("Pairing refused"));
  assert.equal(await reveal.isChecked(),false);
  assert.equal(await page.locator("#pair").getAttribute("type"),"password");
  await page.fill("#pair","test-pet");await page.click("#usePet");await page.waitForSelector("#settings:enabled");
  assert.equal(await reveal.isVisible(),false);
  assert.equal(await page.inputValue('[name=ssid]'),"pet Wi-Fi");
  assert.equal(await page.locator("#saved-networks option").count(),2);
  await page.selectOption("#saved-networks","Hotspot");
  await page.click("#saved-connect");
  await page.waitForFunction(()=>document.querySelector("#petNetwork").textContent==="Hotspot");
  await page.selectOption("#saved-networks","pet Wi-Fi");
  page.once("dialog",dialog=>dialog.dismiss());await page.click("#saved-remove");
  assert.equal(await page.locator("#saved-networks option").count(),2);
  page.once("dialog",dialog=>dialog.accept());await page.click("#saved-remove");
  await page.waitForFunction(()=>document.querySelector("#saved-networks").options.length===1);
  assert.equal(await page.locator("#saved-networks").inputValue(),"Hotspot");
  await page.getByText("Wake phrase",{exact:true}).click();await page.click("#wake-switch");
  await page.waitForFunction(()=>document.querySelector("#wake-switch").textContent==="Disable wake phrase");
  await page.click("#scan");await page.selectOption("#networks","Café");
  assert(await page.locator('#networks option[value=Office]').isDisabled());
  assert.equal(await page.inputValue('[name=ssid]'),"Café");await page.click("#wifi button[type=submit], #wifi button:not([type])");
  await page.waitForFunction(()=>document.querySelector("#wifiResult").textContent.includes("Wi-Fi settings saved"));
  assert.equal(await page.evaluate(()=>framesReceived.filter(f=>f.body?.ssid && !f.body.action).length),1);
  await page.fill("#bridge-ip","192.168.1.20");await page.fill("#bridge-fqdn","gateway.example");
  await page.click("#save-bridge");await page.waitForFunction(()=>document.querySelector("#bridge-notice").textContent.includes("settings saved"));
  assert.equal(await page.evaluate(()=>framesReceived.find(f=>f.body?.action==="bridge_gateway").body.token),"");
  await page.evaluate(()=>{window.dropReply=true;});await page.click("#save-bridge");
  await page.waitForFunction(()=>document.querySelector("#bridge-notice").textContent.includes("before retrying"));
  assert.equal(await page.evaluate(()=>framesReceived.filter(f=>f.body?.action==="bridge_gateway").length),2);
  assert(await page.evaluate(()=>framesReceived.filter(f=>f.code==="BEEF").every(f=>f.op==="identify")));
  assert.equal(await page.locator("#tailscale-setup, #unified-setup").count(),0);
  await page.click("#disconnect");assert.equal(await page.inputValue("#pair"),"");
  await page.evaluate(()=>{window.legacy=true;window.dropReply=false;});
  await page.click("#connect");await page.click("#browsePorts");
  await page.waitForFunction(()=>document.querySelector("#chooseMessage").textContent.includes("Unplug only"));
  await page.evaluate(()=>cable("disconnect",0));
  await page.waitForFunction(()=>document.querySelector("#chooseMessage").textContent.includes("ports changed"));
  await page.click("#browsePorts");
  await page.waitForFunction(()=>document.querySelector("#chooseMessage").textContent.includes("Unplug only"));
  await page.evaluate(()=>{cable("disconnect",1);cable("connect",1);});
  await page.getByRole("button",{name:"Use the reconnected pet"}).click();
  await page.fill("#pair","test-pet");await page.click("#usePet");await page.waitForSelector("#settings:enabled");
  assert.equal(await page.locator("#wifiScan").isVisible(),false);
  assert.equal(await page.locator("#saved-limit").isVisible(),true);
  assert.equal(await page.locator("#saved-connect").isVisible(),false);
  assert.equal(await page.locator("#saved-networks option").count(),1);
  await page.click("#disconnect");
  if (process.argv.includes("--settings-only") || !process.env.PET_PRIOR_APP) {
    assert.deepEqual(await page.locator("nav button").allTextContents(), ["Phone setup", "USB settings"]);
    assert.equal(await page.locator('#update, #flash, a[href*="/releases"]').count(), 0);
    await page.goto(new URL("#firmware", page.url()).href);
    await page.waitForSelector("#phone:visible");
    await assert.rejects(readFile("dist/firmware.bin"), {code:"ENOENT"});
    assert.deepEqual(errors, []);
    console.log("PASS public LAN-only notice, phone instructions, USB configuration and withheld firmware.");
    return;
  }
  await page.getByRole("button",{name:"Firmware",exact:true}).click();
  assert.equal(await page.isDisabled("#flash"),true);
  // The simulated flash contains only public release bytes, a public partition table, and generated canaries.
  const original=await readFile(process.env.PET_PRIOR_APP);
  const table=await readFile(process.env.PET_PARTITION_TABLE||"../apps/unified-pet/build/partition_table/partition-table.bin");
  const flash=new Uint8Array(0x1000000).fill(0xa5);flash.set(table,0x8000);flash.set(original,0x10000);
  let writes=0,corrupt=false;
  await page.exposeFunction("flashRead",(a,n)=>Buffer.from(flash.subarray(a,a+n)).toString("base64"));
  await page.exposeFunction("flashMd5",(a,n)=>bytesToHex(md5(flash.subarray(a,a+n))));
  await page.exposeFunction("program",async(a,n)=>{assert.equal(a,65536);const b=await readFile("dist/firmware.bin");assert.equal(n,b.length);flash.set(b,a);writes++;});
  await page.exposeFunction("alter",()=>{corrupt=!corrupt;flash[0x8000]^=1;});
  const result=await page.evaluate(async()=>{
    const {prepareUpdate,writeUpdate,checkImage,restartPet,ESPLoader,PetTransport}=await import("./tests.js");
    // Feed actual Web Serial chunks through the pinned reader. Split each
    // escaped delimiter across reads, including a frame spanning 4 KiB.
    let input, readerCount=0;
    const stream=new ReadableStream({start(controller){input=controller;}});
    const serial={readable:{getReader(){readerCount++; return stream.getReader();}}};
    const wire=new PetTransport(serial,false); wire.romRead=true;
    const receiving=wire.readLoop();
    const decoded=wire.read(1000);
    input.enqueue(Uint8Array.of(0xc0,0xdb));
    await new Promise(resolve=>setTimeout(resolve,5));
    input.enqueue(Uint8Array.from([0xdc,...new Uint8Array(4092),0xdb]));
    await new Promise(resolve=>setTimeout(resolve,5));
    input.enqueue(Uint8Array.of(0xdd,0xc0,0xc0,0x42,0xc0));
    const packet=await decoded, second=await wire.read(1000);
    if(packet.length!==4094 || packet[0]!==0xc0 || packet.at(-1)!==0xdb ||
       second.length!==1 || second[0]!==0x42 || readerCount!==1)
      throw Error("Fragmented Web Serial frame or following packet was lost");
    serial.readable=null;
    input.close();
    await receiving;
    const resetSignals=[];
    const bootFragments=["I (1290) pet: UI ","ready; microphone only after a tap."];
    let released=false,flushed=false;
    await restartPet({
      async setSignals(dtr,rts){
        resetSignals.push([dtr,rts]);
        if(!rts){
          if(!flushed) throw Error("Old input was still buffered at reset release");
          released=true;
        }
      },
      flushInput(){flushed=true;},
      peek(){
        if(!released)throw Error("Boot checked before reset release");
        return new TextEncoder().encode(bootFragments.shift()||"");
      }
    });
    if(JSON.stringify(resetSignals)!=="[[false,true],[false,false]]" || bootFragments.length)
      throw Error("Normal boot pulse and fresh UI acknowledgement required");
    const raw=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0));
    let file=new Blob(), fault="";
    const handle={getFile:async()=>file,createWritable:async()=>({write:async data=>{file=new Blob([data]);},close:async()=>{},abort:async()=>{}})};
    let cached, cachedStart=-1;
    const loader=Object.assign(new ESPLoader({transport:{getInfo:()=> "fixture"},baudrate:115200}),{chip:{readMac:async()=>"test-board"},
      async checkCommand(_label, op, payload, _checksum, expected) {
        const args=new DataView(payload.buffer,payload.byteOffset,payload.byteLength);
        if(op!==0x0e || payload.length!==8 || expected!==64) throw Error("Invalid ROM read");
        const addr=args.getUint32(0,true), size=args.getUint32(4,true);
        if(size<1 || size>64) throw Error("Unbounded ROM read");
        if(fault==="disconnect") throw Error("USB interrupted");
        if(fault==="short" || fault==="once"){
          if(fault==="once")fault="wrongByteOnce";
          return new Uint8Array(17);
        }
        const start=Math.floor(addr/262144)*262144;
        if(start!==cachedStart){cached=raw(await flashRead(start,262144));cachedStart=start;}
        const packet=new Uint8Array(64);
        packet.set(cached.subarray(addr-start,addr-start+size));
        if(fault==="wrongByteOnce"){packet[0]^=1;fault="";}
        return packet;
      },
      transport:{async drainInput(){}},
      flashMd5sum:async(a,n)=>fault==="digest"?"0".repeat(32):flashMd5(a,n),writeFlash:async opts=>{if(opts.eraseAll||opts.fileArray.length!==1)throw Error("unsafe write");await program(opts.fileArray[0].address,opts.fileArray[0].data.length);}});
    const device={loader,revision:2,mac:"test-board"};
    const expectFailure=async f=>{try{await f();return false;}catch{return true;}};
    const bad=await expectFailure(()=>checkImage(new Uint8Array(256),2,true));
    const transportFailures=[];
    for(fault of ["disconnect","short","digest"]) transportFailures.push(await expectFailure(()=>prepareUpdate(device,handle,()=>{})));
    fault="";
    cachedStart=-1;await alter();const tableRefused=await expectFailure(()=>prepareUpdate(device,handle,()=>{}));await alter();
    const broken={...handle,getFile:async()=>new Blob()};
    const diskRefused=await expectFailure(()=>prepareUpdate(device,broken,()=>{}));
    file=new Blob();fault="once";cachedStart=-1;
    const plan=await prepareUpdate(device,handle,()=>{});await writeUpdate(device,plan,()=>{});
    const replayRefused=await expectFailure(()=>writeUpdate(device,plan,()=>{}));
    return [bad,...transportFailures,tableRefused,diskRefused,file.size,plan.installed.version,replayRefused];
  });
  assert.deepEqual(result,[true,true,true,true,true,true,16777216,"0.3.21-amplifier",true]);assert.equal(writes,1);assert.equal(corrupt,false);
  assert.deepEqual(errors,[]);console.log("PASS phone QR instructions, named selection between two pets, legacy cable match, USB pairing, Wi-Fi scan/save confirmation, independent credentials, lost acknowledgement and verified app-only update with synthetic flash.");
}
try { await testSetup(); } finally {await browser?.close();server.close();}
