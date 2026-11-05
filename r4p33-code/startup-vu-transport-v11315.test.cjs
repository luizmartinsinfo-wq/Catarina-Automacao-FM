const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const read=name=>fs.readFileSync(path.join(__dirname,'web',name),'utf8');

test('transport keeps all five commands visibly enabled and removes permanent pause glow',()=>{
 const css=read('transport-contrast-v11315.css');
 const html=read('index.html');
 for(const name of ['play','next','center','stop'])assert.match(css,new RegExp(`\\.v56-command-${name}\\s*\\{`));
 assert.match(css,/#queueQuickPause\s*\{/);
 assert.match(css,/\.v56-command:disabled/);
 assert.match(css,/:enabled:hover/);
 assert.match(html,/transport-contrast-v11315\.css/);
});

test('official WASAPI VU uses an independent lightweight endpoint',()=>{
 const client=read('native-program-official.js');
 const server=fs.readFileSync(path.join(__dirname,'native_program_windows.go'),'utf8');
 assert.match(client,/api\('native-program\?levels=1'\)/);
 assert.match(client,/setInterval\(pollNativeLevels,55\)/);
 assert.ok(server.indexOf('Get("levels") == "1"')<server.indexOf('mgr.opMu.Lock()'));
 assert.match(server,/p\.mixer\.levels\(\)/);
});
