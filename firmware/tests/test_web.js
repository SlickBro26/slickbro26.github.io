const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const elements=new Map();
class Element{
 constructor(){this._value='';this.type='';this.checked=false;this.disabled=false;this.hidden=false;this.style={};this.classList={toggle(){}};this.items=[];}
 get value(){return this._value}set value(x){this._value=String(x)}
 replaceChildren(...items){this.items=items;this.value=items[0]?.value??''}
 append(...items){this.items.push(...items)}
 set innerHTML(s){for(const m of s.matchAll(/<(input|select)[^>]*id="([^"]+)"[^>]*>/g)){const e=get(m[2]);if(m[0].includes('type="checkbox"'))e.type='checkbox';}}
}
function get(id){if(!elements.has(id))elements.set(id,new Element());return elements.get(id)}
const html=fs.readFileSync('web/index.html','utf8');
for(const m of html.matchAll(/<(input|select|button|div|span|section|main|small|nav)[^>]*id="([^"]+)"[^>]*>/g)){
 const e=get(m[2]),type=m[0].match(/type="([^"]+)"/),value=m[0].match(/value="([^"]+)"/);if(type)e.type=type[1];if(value)e.value=value[1];
}
const sandbox={document:{getElementById:get,createElement:()=>new Element(),createTextNode:s=>s,querySelectorAll:()=>[]},Option:class{constructor(s,v){this.text=s;this.value=String(v)}},console,Uint8Array,DataView,Number,Math,setTimeout:(fn)=>{fn()}};
vm.createContext(sandbox);const run=js=>vm.runInContext(js,sandbox);
run(html.split('<script>')[1].split('</script>')[0]);
const set=(id,v)=>get(id).value=v;
(async()=>{
 assert.equal(run('names.length'),130);assert.equal(run('channelMeta.length'),130);
 const records=new Map(),writes=[];let slot=0,kind=0,index=0,customSlot=0;
 const b=(n)=>new Uint8Array(n),v=x=>new DataView(x.buffer);
 const pf=(k,i)=>{const x=b([22,25,19,22,6][k]);x.set([1,k,i]);if(k===0)x[4]=255;if(k===3&&i<8){x.set([0x25,0xc9,0xe8],3);const s='Color '+i;for(let j=0;j<s.length;j++)x[6+j]=s.charCodeAt(j)}if(k===4)x.set([100,25,0],3);return x};
 const gb=i=>{const x=b(34);x.set([2,i,i,0,0,5,6,3,0,0]);[0,100,15,5,80,95].forEach((n,j)=>v(x).setFloat32(10+4*j,n,true));return x};
 const cb=i=>{const x=b(16);x.set([1,i,0,2,2,0]);v(x).setUint16(6,1535,true);v(x).setFloat32(8,.125,true);v(x).setFloat32(12,-12.5,true);return x};
 const read=(k,fn)=>v((records.get(k)||fn()).slice());
 const write=(k,x)=>{records.set(k,x.slice());writes.push(k)};
 sandbox.mocks={
  slot:{async writeValueWithResponse(x){slot=x[0]}},
  data:{async readValue(){return read('g'+slot,()=>gb(slot))},async writeValueWithResponse(x){assert.equal(x[1],slot);write('g'+slot,x)}},
  prefs:{async readValue(){return read('p'+kind+':'+index,()=>pf(kind,index))},async writeValueWithResponse(x){if(x.length===2){kind=x[0];index=x[1]}else{assert.equal(x[1],kind);assert.equal(x[2],index);write('p'+kind+':'+index,x)}}},
  custom:{async readValue(){return read('c'+customSlot,()=>cb(customSlot))},async writeValueWithResponse(x){if(x.length===1)customSlot=x[0];else write('c'+customSlot,x)}},
  fonts:{async readValue(){return read('fonts',()=>Uint8Array.of(1,1,1,1,1))},async writeValueWithResponse(x){write('fonts',x)}},
  engine:{async readValue(){return read('engine',()=>b(4))},async writeValueWithResponse(x){write('engine',x)}}
 };
 run('chars=mocks;connected=true');await run('loadPalette()');await run('loadGauge()');
 assert.equal(run('palette.length'),8);
 set('channel',14);get('channel').onchange();await new Promise(r=>setImmediate(r));
 set('gaugeName','Spark advance');set('precision',2);set('placement',3);set('smoothing',90);
 get('enabled0').checked=true;set('count0',2);set('join0',1);set('condCh00',0);set('condOp00',0);set('condVal00',1200);set('condCh01',10);set('condOp01',2);set('condVal01',60);set('delay0',1.5);set('grace0',3);set('hyst0',2);
 run('preview()');assert.match(get('previewValue').textContent,/\.\d\d°$/);
 await run('saveGauge()');assert.equal(records.get('g0')[2],14);assert.deepEqual(Array.from(records.get('p0:0').slice(0,6)),[1,0,0,90,2,3]);
 assert.deepEqual(Array.from(records.get('p1:0').slice(0,9)),[1,1,0,2,1,15,0,30,0]);
 assert.equal(v(records.get('p1:0')).getFloat32(9,true),2);
 // Unsaved edits preserved on position changes.
 set('gaugeName','Unsaved');set('slot',1);get('slot').onchange();await new Promise(r=>setImmediate(r));set('slot',0);get('slot').onchange();assert.equal(get('gaugeName').value,'Unsaved');
 // RGB add, edit and assign.
 get('paletteAdd').onclick();set('paletteName','Purple');set('paletteHex','#955dfe');await run('savePalette()');
 assert.deepEqual(Array.from(records.get('p3:8').slice(0,6)),[1,3,8,0x95,0x5d,0xfe]);assert.equal(run('palette.length'),9);
 set('color0',8);await run('saveGauge()');assert.equal(records.get('g0')[3],8);
 // independent brightness, fonts, names
 await run('loadBrightness()');set('night',15);set('activeProfile',1);await run('saveBrightness()');assert.deepEqual(Array.from(records.get('p4:0')),[1,4,0,100,15,1]);
 await run('loadFonts()');set('font0',3);set('font3',0);await run('saveFonts()');assert.deepEqual(Array.from(records.get('fonts')),[1,3,1,1,0]);
 run('selectedAlias=14');await run('loadAlias()');set('aliasName','Ign timing');await run('saveAlias()');assert.equal(String.fromCharCode(...records.get('p2:14').slice(3,13)),'Ign timing');
 // existing CAN custom packet
 run('selectedCustom=3');await run('loadCustom()');assert.equal(get('customId').value,'1535');assert.equal(get('customAdd').value,'-12.5');get('customEnable').checked=true;get('customSigned').checked=true;set('customEndian',1);set('customScale',.25);
 await run('saveCustom()');assert.deepEqual(Array.from(records.get('c3').slice(0,8)),[1,3,7,2,2,0,255,5]);assert.equal(v(records.get('c3')).getFloat32(8,true),.25);
 set('customOffset',7);const n=writes.length;await assert.rejects(run('saveCustom()'),/Invalid byte/);assert.equal(writes.length,n);
 set('injEvents',2);await run('saveEngine()');assert.equal(v(records.get('engine')).getFloat32(0,true),2);
 // New RC2 services: a single grouped edit, no sequential base/alarm writes.
 let groups=0, credential=Uint8Array.from('first-password-123',c=>c.charCodeAt(0)),statuses=[1,2,0];
 sandbox.mocks.bundle={async writeValueWithResponse(x){assert.equal(x.length,106);groups++;
   const i=x[1];assert.equal(x[36],i);assert.equal(x[58],i*2);assert.equal(x[83],i*2+1);
   write('g'+i,x.slice(0,34));write('p0:'+i,x.slice(34,56));write('p1:'+(i*2),x.slice(56,81));write('p1:'+(i*2+1),x.slice(81,106));
 }};
 sandbox.mocks.password={async readValue(){return v(credential)},async writeValueWithResponse(x){credential=x.slice()}};
 sandbox.mocks.save={async readValue(){return v(Uint8Array.of(statuses.shift()??2))}};
 run('selectedSlot=0');await run('loadGauge()');set('gaugeName','RC2 bundle');await run('saveGauge()');assert.equal(groups,1);
 assert.equal(await run('waitForSaved()'),'Saved to flash.');
 await assert.rejects(run('waitForSaved()'),/flash save not confirmed/);
 await run('loadSecurity()');assert.equal(get('otaPassword').value,'first-password-123');assert.equal(get('otaPassword').type,'password');
 set('otaPassword','short');await assert.rejects(run('saveSecurity()'),/12–63/);
 set('otaPassword','new-password-123');await run('saveSecurity()');assert.equal(String.fromCharCode(...credential),'new-password-123');
 // V6.4: custom page layouts and stable, sparse gauge IDs.
 sandbox.mocks.pageLayout={async readValue(){return read('layout',()=>Uint8Array.of(1,2,2,4,2,2,2,2,1,1,1,1))},async writeValueWithResponse(x){write('layout',x)}};
 await run('loadPages()');assert.deepEqual(get('slot').items.map(x=>x.value),['0','1','2','3','4','5']);
 set('pageCount',6);get('pageCount').onchange();assert.equal(get('pageRow5').hidden,false);
 for(let i=0;i<6;i++)set('pageLayout'+i,4);
 await run('savePages()');assert.equal(get('slot').items.length,24);
 assert.deepEqual(get('slot').items.slice(0,8).map(x=>x.value),['0','1','6','7','2','3','4','5']);
 assert.equal(get('slot').items.at(-1).value,'23');
 set('slot',23);get('slot').onchange();await new Promise(r=>setImmediate(r));
 assert.equal(run('selectedSlot'),23);set('gaugeName','Last gauge');await run('saveGauge()');
 assert.equal(records.get('g23')[1],23);
 assert.equal(records.get('p1:47')[2],47);
 set('gaugeName','Hidden draft');set('pageCount',1);get('pageCount').onchange();set('pageLayout0',1);
 await run('savePages()');assert.equal(get('slot').items.length,1);assert.equal(run('selectedSlot'),0);
 assert.equal(get('pageRow5').hidden,true);
 assert.equal(records.get('layout')[7],4); // hidden page's layout retained
 set('pageCount',6);set('pageLayout0',3);await run('savePages()');
 assert.equal(get('slot').items.length,23);
 assert.deepEqual(get('slot').items.slice(0,3).map(x=>x.value),['0','1','6']);
 set('slot',23);get('slot').onchange();assert.equal(get('gaugeName').value,'Hidden draft');
 await run('loadFonts()');set('extraFont3',3);await run('saveFonts()');assert.equal(records.get('layout')[11],3);
 assert.equal(records.get('layout')[2],3);
 // Out-of-range records are rejected before any UI remapping.
 const valid=records.get('layout').slice();const corrupt=valid.slice();corrupt[7]=0;records.set('layout',corrupt);
 await assert.rejects(run('loadPages()'),/Invalid page layout/);records.set('layout',valid);
 // Old firmware still exposes exactly six original gauge IDs.
 delete sandbox.mocks.pageLayout;await run('applyLayoutRecord(null)');assert.equal(get('slot').items.length,6);
 assert.equal(get('slot').items.at(-1).value,'5');
 run('disconnected()');assert.equal(get('otaPassword').value,'');
 run('disconnected()');assert.equal(get('save').disabled,true);
 console.log('Browser-script mock-GATT tests passed: gauge drafts, conditional alarms, RGB, brightness, fonts, names, CAN mapping, injector duty, configurable pages, hidden drafts and legacy fallback.');
})().catch(e=>{console.error(e);process.exitCode=1});
