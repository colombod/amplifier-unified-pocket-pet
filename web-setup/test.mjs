import assert from "node:assert/strict";
import {readFile} from "node:fs/promises";
import {createServer} from "node:http";
import {build} from "esbuild";
import {chromium} from "playwright-core";
import {md5} from "@noble/hashes/legacy";
import {bytesToHex} from "@noble/hashes/utils";
import {fileURLToPath} from "node:url";
process.chdir(fileURLToPath(new URL(".",import.meta.url)));
const testBundle = (await build({stdin:{contents:'export * from "./flash.js";',resolveDir:process.cwd()},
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
try {
  browser=await chromium.launch({executablePath:process.env.CHROME_PATH||"/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",headless:true});
  const page=await browser.newPage({viewport:{width:390,height:844}});
  const errors=[];page.on("pageerror",e=>errors.push(e.message));
  await page.addInitScript(()=>{
    let wake=false,ssid="pet Wi-Fi",generation=0;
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
          if (ok && body?.ssid) {ssid=body.ssid;generation++;}
          const msg=identity?{board:"pocket-pet-amoled-1.8-v2",setup_name:"Amplifier-Assistant-"+code+"-Setup",mac:"22:33:44:55:66:"+last,firmware_version:"setup-test"}:
            m[3]==="status"?{firmware_version:"setup-test",ssid,saved_ssid:ssid,configure_generation:generation,connected:true,
              settings_saved:true,message:"Ready",wifi_scan_supported:!window.legacy,wake_trained:true,wake_enabled:wake}:
            m[3]==="networks"?[{ssid:"Café"},{ssid:"Office",enterprise:true}]:
            body?.action==="wake_phrase"?{wake_enabled:wake}:
            body?.action==="bridge_gateway"?{bridge_saved:true,bridge_token_saved:true}:
            body?.action==="tailscale_key"?{tailscale_key_saved:true}:
            body?.action==="unified_target"?{unified_target_saved:true}:{};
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
  assert.equal(await page.locator("#phone").isVisible(),true);
  assert.match(await page.locator("#phone").innerText(),/QR code/);
  assert.equal(await page.locator("#phone a").getAttribute("href"),"http://192.168.4.1/");
  assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth));
  await page.getByRole("button",{name:"USB settings",exact:true}).click();
  await page.click("#connect");await page.getByRole("button",{name:/Amplifier-Assistant-CAFE/}).click();
  assert.equal(await page.locator("#settings").isVisible(),false);
  assert(await page.evaluate(()=>framesReceived.every(f=>f.op==="identify")));
  await page.fill("#pair","wrong-pin");await page.click("#usePet");await page.waitForFunction(()=>document.querySelector("#usbStatus").textContent.includes("Pairing refused"));
  await page.fill("#pair","test-pet");await page.click("#usePet");await page.waitForSelector("#settings:enabled");
  assert.equal(await page.inputValue('[name=ssid]'),"pet Wi-Fi");
  await page.getByText("Wake phrase",{exact:true}).click();await page.click("#wake-switch");
  await page.waitForFunction(()=>document.querySelector("#wake-switch").textContent==="Disable wake phrase");
  await page.click("#scan");await page.selectOption("#networks","Café");
  assert(await page.locator('#networks option[value=Office]').isDisabled());
  assert.equal(await page.inputValue('[name=ssid]'),"Café");await page.click("#wifi button[type=submit], #wifi button:not([type])");
  await page.waitForFunction(()=>document.querySelector("#wifiResult").textContent.includes("Wi-Fi settings saved"));
  assert.equal(await page.evaluate(()=>framesReceived.filter(f=>f.body?.ssid).length),1);
  await page.getByText("Tailscale enrollment key",{exact:true}).click();
  await page.fill("#tailscale-key","synthetic-key");await page.click("#save-tailscale");
  await page.waitForFunction(()=>document.querySelector("#tailscale-key").value==="");
  await page.click("#save-tailscale");
  await page.fill("#bridge-ip","192.168.1.20");await page.fill("#bridge-fqdn","gateway.example");
  await page.click("#save-bridge");await page.waitForFunction(()=>document.querySelector("#bridge-notice").textContent.includes("settings saved"));
  assert.equal(await page.evaluate(()=>framesReceived.find(f=>f.body?.action==="bridge_gateway").body.token),"");
  await page.getByText("Unified peer",{exact:true}).click();
  await page.fill("#unified-host","example.test");await page.click("#save-unified");
  await page.waitForFunction(()=>document.querySelector("#unified-notice").textContent.includes("peer saved"));
  await page.evaluate(()=>{window.dropReply=true;});await page.click("#save-unified");
  await page.waitForFunction(()=>document.querySelector("#unified-notice").textContent.includes("before retrying"));
  assert.equal(await page.evaluate(()=>framesReceived.filter(f=>f.body?.action==="unified_target").length),2);
  assert(await page.evaluate(()=>framesReceived.filter(f=>f.code==="BEEF").every(f=>f.op==="identify")));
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
  await page.click("#disconnect");
  await page.getByRole("button",{name:"Firmware",exact:true}).click();assert.equal(await page.isDisabled("#flash"),true);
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
    const {prepareUpdate,writeUpdate,checkImage}=await import("./tests.js");
    const raw=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0));const hex=s=>Uint8Array.from(s.match(/../g),v=>parseInt(v,16));
    let last, data, cursor, frameSize, waitingAck, file=new Blob(), fault="";
    const handle={getFile:async()=>file,createWritable:async()=>({write:async data=>{file=new Blob([data]);},close:async()=>{},abort:async()=>{}})};
    const loader={chip:{readMac:async()=>"test-board"}, ESP_READ_FLASH:0xd2,
      async checkCommand(_label, op, payload) {
        const args=new DataView(payload.buffer,payload.byteOffset,payload.byteLength);
        if(op!==0xd2 || payload.byteLength!==16 || args.getUint32(12,true)!==1) throw Error("Invalid read window");
        last=[args.getUint32(0,true),args.getUint32(4,true)];
        frameSize=args.getUint32(8,true);
        if(frameSize<1 || frameSize>1024) throw Error("Data frame exceeds link capacity");
        data=raw(await flashRead(...last));cursor=0;waitingAck=false;
        return 0;
      },
      transport:{
        async read() {
          if(fault==="disconnect") throw Error("USB interrupted");
          if(waitingAck) throw Error("Missing frame acknowledgement");
          if(cursor===data.length) return fault==="digest" ? new Uint8Array(16) : hex(await flashMd5(...last));
          const packet=data.subarray(cursor,cursor+frameSize);
          cursor+=packet.length;waitingAck=true;
          return fault==="short" ? packet.subarray(1) : packet;
        },
        async write(ack) {
          if(!waitingAck || ack.length!==4 || new DataView(ack.buffer,ack.byteOffset,4).getUint32(0,true)!==cursor)
            throw Error("Invalid frame acknowledgement");
          waitingAck=false;
        }
      },
      flashMd5sum:flashMd5,writeFlash:async opts=>{if(opts.eraseAll||opts.fileArray.length!==1)throw Error("unsafe write");await program(opts.fileArray[0].address,opts.fileArray[0].data.length);}};
    const device={loader,revision:2,mac:"test-board"};
    const expectFailure=async f=>{try{await f();return false;}catch{return true;}};
    const bad=await expectFailure(()=>checkImage(new Uint8Array(256),2,true));
    const transportFailures=[];
    for(fault of ["disconnect","short","digest"]) transportFailures.push(await expectFailure(()=>prepareUpdate(device,handle,()=>{})));
    fault="";
    await alter();const tableRefused=await expectFailure(()=>prepareUpdate(device,handle,()=>{}));await alter();
    const broken={...handle,getFile:async()=>new Blob()};
    const diskRefused=await expectFailure(()=>prepareUpdate(device,broken,()=>{}));
    file=new Blob();
    const plan=await prepareUpdate(device,handle,()=>{});await writeUpdate(device,plan,()=>{});
    const replayRefused=await expectFailure(()=>writeUpdate(device,plan,()=>{}));
    return [bad,...transportFailures,tableRefused,diskRefused,file.size,plan.installed.version,replayRefused];
  });
  assert.deepEqual(result,[true,true,true,true,true,true,16777216,"0.3.21-amplifier",true]);assert.equal(writes,1);assert.equal(corrupt,false);
  assert.deepEqual(errors,[]);console.log("PASS phone QR instructions, named selection between two pets, legacy cable match, USB pairing, Wi-Fi scan/save confirmation, independent credentials, lost acknowledgement and verified app-only update with synthetic flash.");
} finally {await browser?.close();server.close();}
