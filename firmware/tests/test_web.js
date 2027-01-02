const assert=require('node:assert/strict'),fs=require('node:fs'),vm=require('node:vm');
const elements=new Map();
class Element{
 constructor(){this._value='';this.type='';this.checked=false;this.disabled=false;this.hidden=false;this.style={};this.classList={toggle(){}};this.items=[];}
 setAttribute(k,v){(this.attrs??={})[k]=String(v)}
 getAttribute(k){return this.attrs?.[k]}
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
const systemTabs=Array.from(html.match(/id="systemTabs"[^>]*>(.*?)<\/div>/s)[1].matchAll(/<button[^>]*data-sub="([^"]+)"[^>]*>([^<]+)<\/button>/g),m=>({dataset:{sub:m[1]},label:m[2].replace('&amp;','&'),classList:{toggle(){}}}));
const sandbox={document:{getElementById:get,createElement:()=>new Element(),createTextNode:s=>s,querySelectorAll:q=>q==='#systemTabs button'?systemTabs:[]},Option:class{constructor(s,v){this.text=s;this.value=String(v)}},console,Uint8Array,DataView,Number,Math,setTimeout:(fn)=>{fn()}};
vm.createContext(sandbox);const run=js=>vm.runInContext(js,sandbox);
run(html.split('<script>')[1].split('</script>')[0]);
const set=(id,v)=>get(id).value=v;
(async()=>{
 assert.equal(get('slot').items.length,0);assert.equal(get('slot').disabled,true);
 assert.equal(get('gaugeEditor').hidden,true);assert.equal(get('gaugeConnectHint').hidden,false);
 assert.deepEqual(systemTabs.map(b=>b.label),['Pages','Security & Backup','Diagnostics']);
 assert.match(html, /id="security" hidden>[\s\S]*?id="backup" class="card"[\s\S]*?<\/div><\/div><\/div><div id="diagnostics"/);
 run("setSub('system','security');setTab('system')");
 assert.equal(get('security').hidden,false);assert.equal(get('diagnostics').hidden,true);
 assert.equal(get('save').disabled,true);assert.equal(get('backupDownload').disabled,true);
 run("setSub('system','diagnostics')");
 assert.equal(get('diagnostics').hidden,false);assert.equal(get('security').hidden,true);
 run("setSub('system','pages');setTab('gauges')");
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
 run('preview()');assert.equal(get('previewValue').textContent,'--'); // old firmware never fabricates data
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
 // V6.4 connection snapshot: 130 native values, explicit missing channels, all 3 blocks.
 let block=0,reads=0,rpm=3200,corruptSnapshot=false;
 sandbox.mocks.snapshot={async writeValueWithResponse(x){assert.equal(x.length,1);block=x[0]},async readValue(){
   reads++;const count=Math.min(48,130-block*48),x=b(3+4*count);x.set([1,corruptSnapshot?99:block,count]);
   for(let i=0;i<count;i++){const ch=block*48+i;v(x).setFloat32(3+4*i,({0:rpm,1:10,2:212,14:16.25,129:17})[ch]??NaN,true)}return v(x)
 }};
 sandbox.mocks.fill={async readValue(){return read('fill'+slot,()=>Uint8Array.of(1,slot,0))},async writeValueWithResponse(x){assert.equal(x[1],slot);write('fill'+slot,x)}};
 await run('loadCanSnapshot()');assert.equal(reads,3);assert.equal(run('snapshotValues[129]'),17);assert.equal(run('snapshotValues[3]'),null);
 rpm=4500;run('preview()');assert.equal(get('previewValue').textContent,'16.25°');
 assert.equal(run('snapshotValues[0]'),3200);assert.equal(reads,3);
 set('channel',0);get('channel').onchange();await new Promise(r=>setImmediate(r));
 set('num0',0);set('num1',6400);set('precision',0);set('placement',1);
 run('preview()');assert.equal(get('previewValue').textContent,'3200');
 assert.equal(get('previewTrack').getAttribute('d'),run('arcPath(205,130,205)'));
 assert.equal(get('previewFill').getAttribute('d'),run('arcPath(205,65,205)'));
 set('fillDirection',1);run('preview()');
 assert.equal(get('previewFill').getAttribute('d'),run('arcPath(335,-65,205)'));
 await run('saveGauge()');assert.deepEqual(Array.from(records.get('fill0')),[1,0,1]);
 assert.equal(get('fillDirection').value,'1');
 set('slot',1);get('slot').onchange();await new Promise(r=>setImmediate(r));
 set('num0',0);set('num1',20);set('fillDirection',0);run('preview()');
 assert.equal(get('previewTrack').getAttribute('d'),run('arcPath(25,130,205)'));
 assert.equal(get('previewFill').getAttribute('d'),run('arcPath(155,-65,205)'));
 set('fillDirection',1);run('preview()');assert.equal(get('previewFill').getAttribute('d'),run('arcPath(25,65,205)'));
 set('slot',0);get('slot').onchange();await new Promise(r=>setImmediate(r));assert.equal(get('fillDirection').value,'1');

 set('channel',3);get('channel').onchange();await new Promise(r=>setImmediate(r));
 assert.equal(get('previewValue').textContent,'--');assert.equal(get('previewFill').getAttribute('d'),'');
 set('channel',2);get('channel').onchange();await new Promise(r=>setImmediate(r));
 set('unit',1);get('unit').onchange();set('precision',2);set('placement',3);run('preview()');
 assert.equal(get('previewValue').textContent,'100.00°C');assert.equal(reads,3);
 // V6.4: custom page layouts and stable, sparse gauge IDs.
 sandbox.mocks.pageLayout={async readValue(){return read('layout',()=>Uint8Array.of(1,2,2,4,2,2,2,2,1,1,1,1))},async writeValueWithResponse(x){write('layout',x)}};
 await run('loadPages()');assert.deepEqual(get('slot').items.map(x=>x.value),['0','1','2','3','4','5']);
 set('pageCount',6);get('pageCount').onchange();assert.equal(get('pageRow5').hidden,false);
 for(let i=0;i<6;i++)set('pageLayout'+i,4);
 await run('savePages()');assert.equal(get('slot').items.length,24);
 assert.deepEqual(get('slot').items.slice(0,8).map(x=>x.value),['0','1','6','7','2','3','4','5']);
 assert.equal(get('slot').items.at(-1).value,'23');
 set('channel',0);get('channel').onchange();await new Promise(r=>setImmediate(r));
 set('num0',0);set('num1',6400);set('fillDirection',1);run('preview()');
 assert.equal(get('previewBarFill').getAttribute('width'),'155');
 assert.equal(get('previewBarFill').getAttribute('x'),'233');
 assert.equal(get('previewTrack').style.display,'none');
 set('fillDirection',0);run('preview()');assert.equal(get('previewBarFill').getAttribute('x'),'78');

 set('slot',23);get('slot').onchange();await new Promise(r=>setImmediate(r));
 assert.equal(run('selectedSlot'),23);set('gaugeName','Last gauge');set('fillDirection',1);await run('saveGauge()');assert.deepEqual(Array.from(records.get('fill23')),[1,23,1]);
 assert.equal(records.get('g23')[1],23);
 assert.equal(records.get('p1:47')[2],47);
 set('gaugeName','Hidden draft');set('pageCount',1);get('pageCount').onchange();set('pageLayout0',1);
 await run('savePages()');assert.equal(get('slot').items.length,1);assert.equal(run('selectedSlot'),0);
 assert.equal(get('pageRow5').hidden,true);
 assert.equal(get('previewTrack').getAttribute('d'),run('arcPath(145,250,203)'));
 assert.equal(records.get('layout')[7],4); // hidden page's layout retained
 set('pageCount',6);set('pageLayout0',3);await run('savePages()');
 assert.equal(get('slot').items.length,23);
 assert.deepEqual(get('slot').items.slice(0,3).map(x=>x.value),['0','1','6']);
 for(const [id,start,sweep] of [[0,190,160],[1,100,70],[6,10,70]]){
   set('slot',id);get('slot').onchange();await new Promise(r=>setImmediate(r));
   set('channel',0);get('channel').onchange();await new Promise(r=>setImmediate(r));
   set('num0',0);set('num1',6400);set('fillDirection',0);run('preview()');
   assert.equal(get('previewTrack').getAttribute('d'),run('arcPath('+start+','+sweep+',205)'));
   assert.equal(get('previewFill').getAttribute('d'),run('arcPath('+(id?start+sweep:start)+','+(id?-sweep/2:sweep/2)+',205)'));
   set('fillDirection',1);run('preview()');
   assert.equal(get('previewFill').getAttribute('d'),run('arcPath('+(id?start:start+sweep)+','+(id?sweep/2:-sweep/2)+',205)'));
 }
 set('slot',23);get('slot').onchange();assert.equal(get('gaugeName').value,'Hidden draft');assert.equal(get('fillDirection').value,'1');
 await run('loadFonts()');set('extraFont3',3);await run('saveFonts()');assert.equal(records.get('layout')[11],3);
 assert.equal(records.get('layout')[2],3);
 // Out-of-range records are rejected before any UI remapping.
 const valid=records.get('layout').slice();const corrupt=valid.slice();corrupt[7]=0;records.set('layout',corrupt);
 await assert.rejects(run('loadPages()'),/Invalid page layout/);records.set('layout',valid);
 // Snapshot changes only on a new fetch; malformed blocks reject the entire snapshot.
 await run('loadCanSnapshot()');assert.equal(run('snapshotValues[0]'),4500);
 corruptSnapshot=true;await assert.rejects(run('loadCanSnapshot()'),/Invalid CAN snapshot/);
 assert.equal(run('snapshotValues'),null);
 delete sandbox.mocks.snapshot;delete sandbox.mocks.fill;await run('loadCanSnapshot()');
 // RC3: a cached V6.3 service listing can still configure V6.4 through prefs.
 const health=b(184);health.set([1,5,0,1]);health.set(Array.from('6.4-rc.3',c=>c.charCodeAt(0)),4);health[36]=0x42;
 for(const off of [68,84,100]){v(health).setUint32(off,3000,true);v(health).setUint32(off+4,2000,true);v(health).setUint32(off+8,1000,true);v(health).setUint32(off+12,1500,true)}
 [131072,98304,71680,33792,27,8000,2,2,1,2,2,0,5,2,1,9000,3].forEach((x,i)=>v(health).setUint32(116+4*i,x,true));
 const oldRead=sandbox.mocks.prefs.readValue,oldWrite=sandbox.mocks.prefs.writeValueWithResponse;
 sandbox.mocks.prefs.readValue=async()=>{
  if(kind===5)return v(health);
  if(kind===6)return v(records.get('layout'));
  if(kind===7)return v(records.get('fill'+slot)||Uint8Array.of(1,slot,0));
  if(kind===8){const count=Math.min(48,130-index*48),x=b(3+4*count);x.set([1,index,count]);for(let i=0;i<count;i++)v(x).setFloat32(3+4*i,i+index*48===0?4500:NaN,true);return v(x)}
  return oldRead();
 };
 sandbox.mocks.prefs.writeValueWithResponse=async x=>{
  if(x.length===2){kind=x[0];index=x[1];return}
  if(kind===6){write('layout',x);return}
  if(kind===7){assert.equal(x[1],slot);write('fill'+slot,x);return}
  return oldWrite(x);
 };
 delete sandbox.mocks.pageLayout;delete sandbox.mocks.fill;delete sandbox.mocks.snapshot;
 const identity=await run('readHealth()');assert.equal(identity.version,'6.4-rc.3');assert.equal(identity.lvgl.ageMs,8000);assert.equal(identity.refreshes,1);
 assert.equal(identity.heaps[0].allocated,1000);run('healthAvailable=true;applyHealthBridge()');
 await run('loadDiagnostics()');assert.equal(get('diagBuild').textContent,'V6.4-rc.3');assert.match(get('diagFresh').textContent,/stale/);
 assert.equal(get('diagCache').textContent,'2');assert.equal(get('diagRendered').textContent,'1');
 await run('loadPages()');assert.equal(get('pageCount').value,'6');
 set('pageCount',3);await run('savePages()');assert.equal(records.get('layout')[1],3);
 await run('loadCanSnapshot()');assert.equal(run('snapshotValues[0]'),4500);
 await run('chars.slot.writeValueWithResponse(Uint8Array.of(0))');
 await run('chars.fill.writeValueWithResponse(Uint8Array.of(1,0,1))');assert.deepEqual(Array.from(records.get('fill0')),[1,0,1]);
 await run('chars.fill.readValue()');
 sandbox.badHealth=health.slice();sandbox.badHealth[3]=2;assert.throws(()=>run('decodeHealth(badHealth)'),/Invalid diagnostic/);
 delete sandbox.mocks.snapshot;delete sandbox.mocks.fill;delete sandbox.mocks.pageLayout;
 sandbox.mocks.prefs.readValue=oldRead;sandbox.mocks.prefs.writeValueWithResponse=oldWrite;

 // RC4 uses the raised scale only when the actual firmware reports that version.
 for(const [v,on] of [['6.3',false],['6.4-rc.3',false],['6.4-rc.4',true],['6.4-rc.10',true],['6.4',true],['6.5',true],['7.0',true],['',false]]) {
  sandbox.fontVersion=v;assert.equal(run('usesRaisedFontScale(fontVersion)'),on);
 }
 run('layoutRecord=Uint8Array.of(1,6,1,4,3,2,4,1,1,1,1,1);selectedSlot=0;lastHealth={version:"6.4-rc.4"}');
 set('placement',1);set('font0',0);run('preview()');assert.equal(get('previewValue').getAttribute('font-size'),'40');
 set('font0',1);run('preview()');assert.equal(get('previewValue').getAttribute('font-size'),'48');
 set('font0',2);run('preview()');assert.equal(get('previewValue').getAttribute('font-size'),'56');
 set('font0',3);run('preview()');assert.equal(get('previewValue').getAttribute('font-size'),'64');
 run('selectedSlot=20');set('extraFont3',2);run('preview()');
 assert.equal(get('previewValue').getAttribute('font-size'),'56');
 run('selectedSlot=2');set('font1',3);set('placement',2);run('preview()');
 assert.equal(get('previewValue').getAttribute('font-size'),'34');
 assert.equal(get('previewUnit').getAttribute('font-size'),'22');
 assert.equal(get('previewBarFill').getAttribute('y'),'63');
 run('lastHealth={version:"6.4-rc.3"};preview()');
 assert.equal(get('previewBarFill').getAttribute('y'),'42');
 // RC4 mock protocol: global channel profile independent of all 24 positions.
 run('sharedProfiles=true; connected=true;healthAvailable=true;lastHealth={version:"6.4-rc.4"};drafts.clear()');
 const modernProfiles=ch=>records.get('profile'+ch)||run('gaugeToProfile(defaultGauge(0,'+ch+'))');
 const modernConfig=i=>records.get('g'+i)||gb(i);
 sandbox.mocks.data.readValue=async()=>{const x=modernConfig(slot).slice();x.set(modernProfiles(x[2]).slice(3,34),3);return v(x)};
 sandbox.mocks.prefs.readValue=async()=>{
  if(kind===9)return v(modernProfiles(index).slice());
  if(kind===10)return read('startup',()=>Uint8Array.of(1,10,0,0,0,0));
  if(kind===13)return read('palette-count',()=>Uint8Array.of(1,13,0,9));
  if(kind===11){const x=b(44);x.set([1,11,0,3]);[100,400,756,4,2560000,6291456,40000,6000000,32000,2].forEach((n,i)=>v(x).setUint32(4+4*i,n,true));return v(x)}
  if(kind===6)return read('layout',()=>Uint8Array.of(1,3,2,4,2,2,2,2,1,1,1,1));
  if(kind===7)return read('fill'+slot,()=>Uint8Array.of(1,slot,0));
  if(kind===0){const x=(records.get('p0:'+index)||pf(0,index)).slice(),p=modernProfiles(modernConfig(index)[2]);x[3]=p[34];x[4]=p[35];return v(x)}
  if(kind===1){const x=pf(1,index);x.set(modernProfiles(modernConfig(Math.floor(index/2))[2]).slice(36+22*(index%2),58+22*(index%2)),3);return v(x)}
  return oldRead();
 };
 sandbox.mocks.prefs.writeValueWithResponse=async x=>{
  if(x.length===2){kind=x[0];index=x[1];return}
  if(kind===9){write('profile'+index,x);return}
  if(kind===10){write('startup',x);return}
  if(kind===13){write('palette-count',x);return}
  if(kind===6){write('layout',x);return}
  if(kind===7){write('fill'+slot,x);return}
  if(kind===12){
   assert.equal(x.length,109);assert.equal(x[2],index);assert.equal(x[4],index);
   const y=x.slice(3),p=b(80);p.set([1,9,y[2]]);p.set(y.slice(3,34),3);p[34]=y[37];p[35]=y[38];p.set(y.slice(59,81),36);p.set(y.slice(84,106),58);
   write('profile'+y[2],p);write('g'+index,y.slice(0,34));write('p0:'+index,y.slice(34,56));return;
  }
  return oldWrite(x);
 };
 sandbox.mocks.save={async readValue(){return v(Uint8Array.of(0))}};
 run('applyHealthBridge();selectedSlot=0');await run('loadPalette()');await run('loadPages(false)');await run('loadGauge()');
 set('channel',43);await get('channel').onchange();set('num1',375);set('precision',3);set('placement',2);set('gaugeName','Main meth');await run('saveGauge()');
 run('selectedSlot=1');await run('loadGauge()');set('channel',43);await get('channel').onchange();
 assert.equal(get('num1').value,'375');assert.equal(get('precision').value,'3');assert.notEqual(get('gaugeName').value,'Main meth');
 set('placement',1);await run('saveGauge()');
 assert.equal(records.get('profile43')[35],3);
 await run('loadPages()');set('startupMode',1);await run('savePages()');assert.equal(records.get('startup')[3],1);
 sandbox.sysDiag=await run('readPref(11,0)');assert.equal(run('decodeSystemDiag(sysDiag).saveFailures'),2);
 run("setSub('system','security');setTab('system')");
 assert.equal(get('security').hidden,false);assert.equal(get('save').hidden,false);
 assert.equal(get('save').textContent,'Save password');assert.equal(get('save').disabled,false);
 assert.equal(get('backupDownload').disabled,false);assert.equal(get('backupRestore').disabled,false);
 run("setSub('system','pages');setTab('gauges')");
 const backup=await run('readBackup()');assert.equal(backup.positions.length,24);assert.equal(backup.profiles.length,130);
 assert.equal(backup.positions[0][2],2);assert.equal(backup.positions[1][2],1);
 assert.equal(backup.profiles[43][35],3);
 assert.equal(JSON.stringify(backup).includes('password'),false);
 sandbox.invalidBackup=JSON.parse(JSON.stringify(backup));sandbox.invalidBackup.profiles[129][35]=7;
 const writesBefore=writes.length;await assert.rejects(run('applyBackup(invalidBackup)'),/Invalid channel profile/);assert.equal(writes.length,writesBefore);
 sandbox.goodBackup=JSON.parse(JSON.stringify(backup));const z=b(4);v(z).setFloat32(0,390,true);sandbox.goodBackup.profiles[43].splice(14,4,...z);
 await run('applyBackup(goodBackup)');assert.match(get('backupStatus').textContent,/Restore complete/);
 const roundtrip=await run('readBackup()');assert.deepEqual(JSON.stringify(roundtrip.profiles),JSON.stringify(sandbox.goodBackup.profiles));
 assert.deepEqual(JSON.stringify(roundtrip.positions),JSON.stringify(sandbox.goodBackup.positions));
 console.log('RC4 mock GATT: channel reuse, position independence, startup, expanded diagnostic decode, full config backup/restore and invalid-file zero writes passed.');
 run('sharedProfiles=false');
 // Old firmware still exposes exactly six original gauge IDs.
 delete sandbox.mocks.pageLayout;await run('applyLayoutRecord(null)');assert.equal(get('slot').items.length,6);
 assert.equal(get('slot').items.at(-1).value,'5');
 run('disconnected()');assert.equal(get('otaPassword').value,'');
 assert.equal(get('slot').items.length,0);assert.equal(get('slot').disabled,true);
 assert.equal(get('gaugeEditor').hidden,true);assert.equal(get('gaugeConnectHint').hidden,false);
 run('disconnected()');assert.equal(get('save').disabled,true);
 console.log('Browser-script mock-GATT tests passed: gauge drafts, conditional alarms, RGB, brightness, fonts, names, CAN mapping, injector duty, configurable pages, hidden drafts and legacy fallback.');
})().catch(e=>{console.error(e);process.exitCode=1});
