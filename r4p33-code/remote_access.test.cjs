'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const read=name=>fs.readFileSync(name,'utf8');
test('R4P38 remote browser never claims lease or starts the official audio engine',()=>{
 const app=read('web/app.js'),remote=read('web/remote-access-r4p38.js');
 assert.match(app,/CATARINA_REMOTE_VIEW=location\.pathname==='\/remote'/);
 assert.match(app,/if\(CATARINA_REMOTE_VIEW\)\{[\s\S]*?return; \/\/ Nenhum lease/);
 assert.match(app,/setInterval\(\(\)=>remoteUpdate\(\),8000\)/);
 assert.match(app,/else if\(queueChanged\)renderQueue\(\)/);
 assert.match(app,/remoteBusy\|\|\(!force&&document.hidden\)/);
 assert.match(remote,/window\.catarinaRemotePaint/);
 assert.match(remote,/if\(anchor&&!row\)/);
 assert.match(remote,/stopImmediatePropagation/);
});
test('R4P38 keeps local-only access disabled until explicit operator action',()=>{
 const src=read('remote_access.go');
 assert.match(src,/func \(a \*App\) remoteAccessManage/);
 assert.match(src,/if !a\.requireLease\(w,r\)/);
 assert.match(src,/remoteLANClient\(r\.RemoteAddr\)/);
 assert.match(src,/http\.MethodGet && r\.Method!=http\.MethodHead/);
 assert.doesNotMatch(src,/\/api\/credentials": a\.credentials/);
 assert.match(read('web/index.html'),/remote-access-r4p38\.js/);
});

test('R4P38 initialises remote interface over HTTP LAN without crypto.randomUUID',()=>{
 const app=read('web/app.js');
 assert.match(app,/const owner=\(\(\)=>\{[\s\S]*?if\(CATARINA_REMOTE_VIEW\)return 'catarina-remote-observer';[\s\S]*?crypto\.randomUUID\(\)/);
});

test('R4P39: explorer starts on HTTP LAN without secure-context randomUUID',()=>{
 const vm=require('node:vm');
 const field={name:'',value:'',autocomplete:'',addEventListener(){}};
 const document={getElementById:id=>id==='explorerSearch'?field:null,addEventListener(){}};
 const window={addEventListener(){}};
 vm.runInNewContext(read('web/explorer.js'),{
  document,window,crypto:{},localStorage:{getItem:()=>null},setInterval:()=>1,Math,Date
 });
 assert.match(field.name,/^catarina-explorer-/);
});
