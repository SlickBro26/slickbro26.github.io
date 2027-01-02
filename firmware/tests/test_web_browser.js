// Run with Node + Playwright + Chromium; tests the actual phone-size DOM and fake GATT.
// No real BLE adapter required. Override CHROMIUM_PATH if necessary.
const assert=require('node:assert/strict');
const {chromium}=require('playwright');
const path=require('node:path');
(async()=>{
 const browser=await chromium.launch({...(process.env.CHROMIUM_PATH?{executablePath:process.env.CHROMIUM_PATH}:{}),headless:true,args:['--no-sandbox']});
 try {
  const page=await browser.newPage({viewport:{width:393,height:852},isMobile:true,hasTouch:true,deviceScaleFactor:1});
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.addInitScript(()=>{
    const record=new Map(), writes=[], len={0:22,1:25,2:19,3:22,4:6,9:80,10:6,11:44,13:4};
    let slot=0,kind=0,index=0,customSlot=0,block=0;
    const u=(a)=>new Uint8Array(a),v=b=>new DataView(b.buffer);
    const setName=(b,o,s)=>{for(let j=0;j<s.length;j++)b[o+j]=s.charCodeAt(j)};
    const palette=[['Cyan',0x25c9e8],['Orange',0xff9b42],['Green',0x43d18b],['Red',0xf05252],['White',0xf2f6fa],['Blue',0x4285f4],['Yellow',0xf5d45d],['Gray',0x8795a4]];
    const makePref=(k,i)=>{const b=u(len[k]);b.set([1,k,i]);if(k===0)b[4]=255;
      if(k===3&&palette[i]){let [n,r]=palette[i];b.set([r>>16,(r>>8)&255,r&255],3);setName(b,6,n)}
      if(k===4)b.set([100,25,0],3);return b};
    const makeGauge=i=>{const b=u(34);b.set([2,i,i,0,0,5,6,3,0,0]);[0,100,15,5,80,95].forEach((n,j)=>v(b).setFloat32(10+4*j,n,true));return b};
    const makeCustom=i=>{const b=u(16);b.set([1,i,0,2,2,0]);v(b).setUint16(6,1535,true);v(b).setFloat32(8,.125,true);v(b).setFloat32(12,-12.5,true);return b};
    const get=(k,make)=>record.has(k)?record.get(k):make();
    const save=(k,b)=>{record.set(k,b.slice());writes.push([k,Array.from(b)])};
    const profile=ch=>get('p9:'+ch,()=>{const p=u(80);p.set([1,9,ch]);p.set(makeGauge(ch).slice(3),3);p[35]=255;return p});
    const config=i=>get('g'+i,()=>makeGauge(i));
    const effective=i=>{const b=config(i).slice();if(window.mockRc4)b.set(profile(b[2]).slice(3,34),3);return b};
    const effectivePref=(k,i)=>{
      const b=get('p'+k+':'+i,()=>makePref(k,i)).slice();
      if(window.mockRc4&&k===0){const p=profile(config(i)[2]);b[3]=p[34];b[4]=p[35]}
      if(window.mockRc4&&k===1)b.set(profile(config(Math.floor(i/2))[2]).slice(36+22*(i%2),58+22*(i%2)),3);
      return b;
    };
    const mk=(n)=>({async readValue(){let b;
       if(n==='12')b=u([slot]);if(n==='13')b=effective(slot);if(n==='14')b=get('c'+customSlot,()=>makeCustom(customSlot));
       if(n==='15')b=get('engine',()=>u(4));if(n==='16')b=get('fonts',()=>u([1,1,1,1,1]));
       if(n==='17'){
         if(window.mockRc3&&kind===5){b=u(184);b.set([1,5,0,1]);setName(b,4,window.mockRc4?'6.4-rc.4':'6.4-rc.3');b[36]=0x42;
           for(const off of [68,84,100]){v(b).setUint32(off,3000,true);v(b).setUint32(off+4,2000,true);v(b).setUint32(off+8,1000,true);v(b).setUint32(off+12,1500,true)}
           [131072,98304,71680,33792,27,8000,2,2,1,2,2,0,5,2,1,9000,3].forEach((x,i)=>v(b).setUint32(116+4*i,x,true));
         }else if(window.mockRc3&&kind===6)b=get('layout',()=>u([1,2,2,4,2,2,2,2,1,1,1,1]));
         else if(window.mockRc3&&kind===7)b=get('fill'+slot,()=>u([1,slot,0]));
         else if(window.mockRc3&&kind===8){const count=Math.min(48,130-index*48);b=u(3+4*count);b.set([1,index,count]);for(let i=0;i<count;i++)v(b).setFloat32(3+4*i,({0:3200,14:16.25,23:50})[48*index+i]??NaN,true)}
         else if(window.mockRc4&&kind===9)b=profile(index);
         else if(window.mockRc4&&kind===10)b=get('p10:0',()=>u([1,10,0,0,0,0]));
         else if(window.mockRc4&&kind===11){b=u(44);b.set([1,11,0,3]);[120,456,756,5,2500000,6291456,42000,6500000,32000,0].forEach((x,i)=>v(b).setUint32(4+i*4,x,true))}
         else if(window.mockRc4&&kind===13)b=get('p13:0',()=>u([1,13,0,9]));
         else b=effectivePref(kind,index);
       }
       if(n==='19')b=u(Array.from('mock-pass-123456',c=>c.charCodeAt(0)));
       if(n==='1c')b=get('fill'+slot,()=>u([1,slot,0]));
       if(n==='1d'){const count=Math.min(48,130-block*48);b=u(3+4*count);b.set([1,block,count]);for(let i=0;i<count;i++)v(b).setFloat32(3+i*4,({0:3200,14:16.25,23:50})[48*block+i]??NaN,true)}
       if(n==='1a')b=u([0]);if(n==='1b')b=get('layout',()=>u([1,2,2,4,2,2,2,2,1,1,1,1]));return v(b.slice())},
      async writeValueWithResponse(b){if(n==='12')slot=b[0];if(n==='13'){if(b[1]!==slot)throw Error('Wrong slot');save('g'+slot,b)}
       if(n==='14'){if(b.length===1)customSlot=b[0];else save('c'+customSlot,b)}
       if(n==='1c')save('fill'+slot,b);if(n==='1d')block=b[0];if(n==='15')save('engine',b);if(n==='16')save('fonts',b);if(n==='1b')save('layout',b);
       if(n==='18'){const i=b[1];save('g'+i,b.slice(0,34));save('p0:'+i,b.slice(34,56));save('p1:'+(i*2),b.slice(56,81));save('p1:'+(i*2+1),b.slice(81));}
       if(n==='17'){if(b.length===2){kind=b[0];index=b[1]}else if(window.mockRc3&&kind===6)save('layout',b);else if(window.mockRc3&&kind===7)save('fill'+slot,b);
       else if(window.mockRc4&&kind===12){const i=b[2],ch=b[5],p=u(80);p.set([1,9,ch]);p.set(b.slice(6,37),3);p[34]=b[40];p[35]=b[41];p.set(b.slice(62,84),36);p.set(b.slice(87,109),58);save('p9:'+ch,p);
        save('g'+i,b.slice(3,37));save('p0:'+i,b.slice(37,59));save('p1:'+(2*i),b.slice(59,84));save('p1:'+(2*i+1),b.slice(84));}
       else{if(b[1]!==kind||b[2]!==index)throw Error('Wrong preference selection');save('p'+kind+':'+index,b)}}}});
    let disconnect;
    const service={async getCharacteristic(id){const n=id.slice(6,8);if((!window.mockModern&&['18','19','1a','1b','1c','1d'].includes(n))||(window.mockRc3&&['1b','1c','1d'].includes(n)))throw new DOMException('Not found','NotFoundError');return mk(n)}};
    const device={addEventListener(n,f){disconnect=f},gatt:{async connect(){return {async getPrimaryService(){return service}}},disconnect(){disconnect?.()}}};
    Object.defineProperty(navigator,'bluetooth',{value:{async requestDevice(){return device}},configurable:true});
    window.mockWrites=writes;
  });
  await page.goto('file://'+path.resolve('web/index.html'));
  // No guessed legacy layouts or editable gauge values before connection.
  const checkDisconnectedGauges=async()=>{
    await page.locator('[data-tab=gauges]').click();
    assert.equal(await page.locator('#slot option').count(),0);
    assert.equal(await page.locator('#slot').isDisabled(),true);
    assert.match(await page.locator('#gaugeConnectHint').textContent(),/Connect.*gauge layouts/);
    assert.equal(await page.locator('#gaugeConnectHint').isVisible(),true);
    assert.equal(await page.locator('#gaugeEditor').isHidden(),true);
  };
  await checkDisconnectedGauges();
  await page.locator('[data-tab=system]').click();
  assert.deepEqual(await page.locator('#systemTabs button').allTextContents(),['Pages','Security & Backup','Diagnostics']);
  await page.locator('#securityTab').click();
  assert.equal(await page.locator('#otaPassword').isVisible(),true);
  assert.equal(await page.locator('#otaPassword').isDisabled(),true);
  assert.equal(await page.locator('#backupDownload').isVisible(),true);
  assert.equal(await page.locator('#backupDownload').isDisabled(),true);
  await page.locator('[data-sub=diagnostics]').click();
  assert.equal(await page.locator('#backupDownload').isHidden(),true);
  assert.equal(await page.locator('#otaPassword').isHidden(),true);
  await checkDisconnectedGauges();
  await page.locator('#connect').click();
  await page.waitForFunction(()=>document.querySelector('#status').textContent.includes('Version unverified')&&document.querySelector('#connect').textContent==='Disconnect');
  assert.equal(await page.locator('#save').isEnabled(),true);
  assert.equal(await page.locator('#channel option').count(),130);
  assert.equal(await page.locator('#slot option').count(),6);
  assert.equal(await page.locator('#gaugeEditor').isVisible(),true);
  assert.equal(await page.locator('#gaugeConnectHint').isHidden(),true);
  // Gauge formatting and drafts survive switching positions.
  await page.locator('#channel').selectOption('14');await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('#gaugeName').fill('Spark advance');await page.locator('#precision').selectOption('2');await page.locator('#placement').selectOption('3');
  await page.locator('#smoothing').evaluate(e=>{e.value='90';e.dispatchEvent(new Event('input',{bubbles:true}))});
  await page.locator('#slot').selectOption('1');await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('#slot').selectOption('0');assert.equal(await page.locator('#gaugeName').inputValue(),'Spark advance');
  assert.equal(await page.locator('#previewValue').textContent(),'--');
  // Both alarm sides, conditions and low/high thresholds.
  await page.locator('[data-sub=alarms]').click();await page.locator('#enabled0').check();
  await page.locator('#count0').selectOption('2');await page.locator('#join0').selectOption('1');
  await page.locator('#condCh00').selectOption('0');await page.locator('#condOp00').selectOption('0');await page.locator('#condVal00').fill('1200');
  await page.locator('#condCh01').selectOption('10');await page.locator('#condOp01').selectOption('2');await page.locator('#condVal01').fill('60');
  await page.locator('#delay0').fill('1.5');await page.locator('#grace0').fill('3');await page.locator('#hyst0').fill('2');
  await page.locator('[data-side="1"]').click();assert.equal(await page.locator('#alarmBody1').isVisible(),false);
  await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  let writes=await page.evaluate(()=>window.mockWrites);
  const get=k=>writes.filter(x=>x[0]===k).at(-1)[1];
  assert.deepEqual(get('p0:0').slice(0,6),[1,0,0,90,2,3]);
  assert.deepEqual(get('p1:0').slice(0,9),[1,1,0,2,1,15,0,30,0]);
  assert.equal(new DataView(Uint8Array.from(get('p1:0')).buffer).getFloat32(9,true),2);
  assert.equal(get('g0')[2],14);
  // Shared palette edited and extended, assigned to a gauge.
  await page.locator('[data-tab=display]').click();await page.locator('[data-sub=palette]').click();
  assert.equal(await page.locator('#paletteCount').textContent(),'8 / 16');
  await page.locator('#paletteAdd').click();await page.locator('#paletteName').fill('Purple');await page.locator('#paletteHex').fill('#955dfe');await page.locator('#save').click();
  await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.locator('#paletteCount').textContent(),'9 / 16');
  writes=await page.evaluate(()=>window.mockWrites);assert.deepEqual(get('p3:8').slice(0,6),[1,3,8,0x95,0x5d,0xfe]);
  await page.locator('[data-tab=gauges]').click();await page.locator('[data-sub=colors]').click();await page.locator('#color0').selectOption('8');
  await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  writes=await page.evaluate(()=>window.mockWrites);assert.equal(get('g0')[3],8);
  // Independent brightness and page fonts.
  await page.locator('[data-tab=display]').click();await page.locator('[data-sub=brightness]').click();
  await page.locator('#night').evaluate(e=>{e.value='15';e.dispatchEvent(new Event('input',{bubbles:true}))});await page.locator('#activeProfile').selectOption('1');await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  writes=await page.evaluate(()=>window.mockWrites);assert.deepEqual(get('p4:0'),[1,4,0,100,15,1]);
  await page.locator('[data-sub=fonts]').click();await page.locator('#font0').selectOption('3');await page.locator('#font3').selectOption('0');await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  writes=await page.evaluate(()=>window.mockWrites);assert.deepEqual(get('fonts'),[1,3,1,1,0]);
  // Names and existing CAN sensor calibration.
  await page.locator('[data-tab=channels]').click();await page.locator('#aliasChannel').selectOption('14');await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('#aliasName').fill('Ign timing');await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  writes=await page.evaluate(()=>window.mockWrites);assert.equal(String.fromCharCode(...get('p2:14').slice(3,13)),'Ign timing');
  await page.locator('[data-sub=canSensors]').click();await page.locator('#customSlot').selectOption('3');await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.locator('#mappingOptions').isVisible(),false);
  await page.locator('#customEnable').check();await page.locator('#customSigned').check();await page.locator('#customEndian').selectOption('1');await page.locator('#customScale').fill('0.25');
  await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  writes=await page.evaluate(()=>window.mockWrites);assert.deepEqual(get('c3').slice(0,8),[1,3,7,2,2,0,255,5]);
  assert.equal(new DataView(Uint8Array.from(get('c3')).buffer).getFloat32(8,true),.25);
  await page.locator('#customOffset').fill('7');await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.match(await page.locator('#message').textContent(),/Invalid byte/);
  await page.locator('[data-sub=engine]').click();await page.locator('#injEvents').fill('2');await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  writes=await page.evaluate(()=>window.mockWrites);assert.equal(new DataView(Uint8Array.from(get('engine')).buffer).getFloat32(0,true),2);
  // No horizontal overflow on mobile; screenshot representative screens.
  for(const t of ['gauges','display','channels']){
    await page.locator('[data-tab='+t+']').click();
    assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
  }
  if(process.env.SCREENSHOTS){
    await page.locator('[data-tab=gauges]').click();await page.locator('[data-sub=layout]').click();await page.evaluate(()=>scrollTo(0,0));await page.screenshot({path:'/tmp/v62_layout.png',fullPage:true});
    await page.locator('[data-tab=display]').click();await page.locator('[data-sub=palette]').click();await page.evaluate(()=>scrollTo(0,0));await page.screenshot({path:'/tmp/v62_palette.png',fullPage:true});
  }
  await page.locator('[data-tab=system]').click();assert.equal(await page.locator('#pagesTab').isVisible(),true);assert.equal(await page.locator('#securityTab').isVisible(),true);assert.equal(await page.locator('#pageCount').isDisabled(),true);
  await page.locator('#connect').click();assert.equal(await page.locator('#save').isDisabled(),true);
  await checkDisconnectedGauges();
  // Same frontend reconnects to an authenticated V6.4 service and reveals Pages.
  await page.evaluate(()=>window.mockModern=true);
  await page.locator('#connect').click();await page.waitForFunction(()=>document.querySelector('#status').textContent.includes('V6.4'));
  await page.locator('[data-tab=system]').click();await page.locator('#pagesTab').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('#pageCount').selectOption('6');
  for(let i=0;i<6;i++)await page.locator('#pageLayout'+i).selectOption('4');
  await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.locator('#slot option').count(),24);
  assert.equal(await page.locator('#slot option').nth(2).getAttribute('value'),'6');
  assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
  if(process.env.SCREENSHOTS)await page.screenshot({path:'/tmp/v64_pages.png',fullPage:true});
  await page.locator('[data-tab=gauges]').click();await page.locator('[data-sub=layout]').click();
  await page.locator('#slot').selectOption('23');await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.locator('#previewValue').textContent(),'50 %');
  assert.equal(await page.locator('#previewBarFill').getAttribute('width'),'155');
  await page.locator('#fillDirection').selectOption('1');
  assert.equal(await page.locator('#previewBarFill').getAttribute('x'),'233');
  await page.locator('#gaugeName').fill('Page six last');await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  writes=await page.evaluate(()=>window.mockWrites);assert.equal(get('g23')[1],23);assert.deepEqual(get('fill23'),[1,23,1]);
  await page.locator('#gaugeName').fill('Keep this draft');
  await page.locator('[data-tab=system]').click();await page.locator('#pagesTab').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('#pageCount').selectOption('1');await page.locator('#pageLayout0').selectOption('3');
  await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.locator('#slot option').count(),3);
  assert.equal(await page.locator('#pageRow5').isHidden(),true);
  await page.locator('#pageCount').selectOption('6');
  await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('[data-tab=gauges]').click();await page.locator('#slot').selectOption('23');
  assert.equal(await page.locator('#gaugeName').inputValue(),'Keep this draft');
  await page.locator('[data-tab=display]').click();await page.locator('[data-sub=fonts]').click();
  await page.locator('#extraFont3').selectOption('3');await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  writes=await page.evaluate(()=>window.mockWrites);assert.equal(get('layout')[11],3);
  await page.locator('#connect').click();await page.locator('[data-tab=system]').click();assert.equal(await page.locator('#pagesTab').isVisible(),true);assert.equal(await page.locator('#pageCount').isDisabled(),true);
  // RC3 reports identity even when an older bonded phone cannot discover new UUIDs.
  await page.evaluate(()=>{window.mockRc3=true});
  await page.locator('#connect').click();await page.waitForFunction(()=>document.querySelector('#status').textContent.includes('V6.4-rc.3'));
  await page.locator('[data-tab=system]').click();assert.equal(await page.locator('#pagesTab').isVisible(),true);
  await page.locator('[data-sub=diagnostics]').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.locator('#diagBuild').textContent(),'V6.4-rc.3');
  assert.equal(await page.locator('#diagCache').textContent(),'2');
  assert.equal(await page.locator('#save').isHidden(),true);
  assert.match(await page.locator('#diagFresh').textContent(),/stale/);
  assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
  await page.locator('#diagAuto').uncheck();await page.locator('#connect').click();
  // RC4 shares profiles across positions and exposes startup, backup and expanded diagnostics.
  await page.evaluate(()=>{window.mockRc4=true});
  await page.locator('#connect').click();await page.waitForFunction(()=>document.querySelector('#status').textContent.includes('V6.4-rc.4'));
  await page.locator('[data-tab=system]').click();await page.locator('[data-sub=pages]').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.locator('#startupMode').isEnabled(),true);
  await page.locator('#startupMode').selectOption('1');await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.evaluate(()=>window.mockWrites.filter(x=>x[0]==='p10:0').at(-1)[1][3]),1);
  await page.locator('[data-sub=diagnostics]').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.locator('#diagExtended').isVisible(),true);
  assert.equal(await page.locator('#diagNvs').textContent(),'120 / 456 / 756');
  await page.locator('[data-tab=gauges]').click();await page.locator('[data-sub=layout]').click();
  await page.locator('#slot').selectOption('0');await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('#channel').selectOption('43');await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('#num1').fill('350');await page.locator('#precision').selectOption('3');await page.locator('#placement').selectOption('2');
  await page.locator('#gaugeName').fill('Meth main');await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('#slot').selectOption('1');await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('#channel').selectOption('43');await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.locator('#num1').inputValue(),'350');assert.equal(await page.locator('#precision').inputValue(),'3');
  assert.notEqual(await page.locator('#gaugeName').inputValue(),'Meth main');
  await page.locator('#placement').selectOption('1');await page.locator('#save').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  await page.locator('[data-tab=system]').click();await page.locator('#securityTab').click();await page.waitForFunction(()=>!document.querySelector('#editor').inert);
  assert.equal(await page.locator('#otaPassword').isVisible(),true);
  assert.equal(await page.locator('#otaPassword').inputValue(),'mock-pass-123456');
  assert.equal(await page.locator('#save').textContent(),'Save password');
  assert.equal(await page.locator('#save').isEnabled(),true);
  assert.equal(await page.locator('#backupDownload').isVisible(),true);
  assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
  assert.equal(await page.locator('#backupDownload').isEnabled(),true);
  const backup=await page.evaluate(()=>readBackup());
  assert.equal(backup.profiles.length,130);assert.equal(backup.positions.length,24);assert.equal(backup.aliases.length,130);
  assert.equal(backup.positions[0][2],2);assert.equal(backup.positions[1][2],1);
  assert.equal(JSON.stringify(backup).includes('mock-pass'),false);
  const bad=structuredClone(backup);bad.profiles[129][35]=9;
  const before=await page.evaluate(()=>window.mockWrites.length);
  await assert.rejects(page.evaluate(b=>applyBackup(b),bad),/Invalid channel profile/);
  assert.equal(await page.evaluate(()=>window.mockWrites.length),before);
  const changed=structuredClone(backup);new DataView(Uint8Array.from(changed.profiles[43]).buffer).getFloat32(14,true);
  const x=new Uint8Array(4);new DataView(x.buffer).setFloat32(0,375,true);changed.profiles[43].splice(14,4,...x);
  await page.evaluate(b=>applyBackup(b),changed);
  assert.match(await page.locator('#backupStatus').textContent(),/Restore complete/);
  const restored=await page.evaluate(()=>readBackup());assert.deepEqual(restored.profiles,changed.profiles);assert.deepEqual(restored.positions,changed.positions);
  await page.locator('#connect').click();await checkDisconnectedGauges();
  assert.deepEqual(errors,[]);
  console.log('Mobile Chromium mock-GATT tests passed: gauge drafts, precision, conditional alarms, RGB palette, brightness, fonts, aliases, CAN mapping, injector duty, V6.4 dynamic pages and hidden drafts, disconnect.');
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
