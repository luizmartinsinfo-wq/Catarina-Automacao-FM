'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const vm=require('node:vm');
const code=fs.readFileSync(path.join(__dirname,'web/studio-layout.js'),'utf8');

test('painel comunica altura real ao salvar e nao bloqueia gestos por falha na gravacao',()=>{
 assert.match(code,/localize\(\)\{this\.layout=\{\.\.\.this\.layout,width:this\.width\(\),height:this\.height\(\)/);
 assert.match(code,/this\.layout=\{\.\.\.this\.layout,width:this\.width\(\),height:this\.height\(\),panels:this\.viewportPreset\(\)/);
 assert.match(code,/sidebar\.open=true/);
 assert.doesNotMatch(code,/pointerDown\(e\)\{\s*if\(this\.layout\.locked\|\|this\.error/);
});

test('arrastar continua funcionando mesmo com erro de salvamento anterior',()=>{
 const context={window:{scrollY:0},document:{body:{classList:{add(){},remove(){}}}},structuredClone,clearTimeout,setTimeout};
 vm.runInNewContext(code+'\nwindow.LayoutTest=StudioPanelLayout;',context);
 const layout=new context.window.LayoutTest();
 const item={id:'player',x:0,y:0,width:400,height:200,z:0};
 layout.layout={locked:false,width:980,height:420,panels:[item]};
 layout.error={message:'problema temporario no servidor',conflict:false};
 layout.localize=()=>{};
 layout.apply=()=>{};
 layout.flushKeyboard=()=>{};
 layout.raise=()=>{};
 layout.elements={player:{classList:{add(){},remove(){}}}};
 layout.canvas={clientWidth:980,clientHeight:420,setPointerCapture(){},hasPointerCapture(){return false},releasePointerCapture(){}};
 const actions=[];layout.enqueue=action=>actions.push(action);
 const target={closest(selector){return selector==='[data-layout-handle]'?{dataset:{layoutHandle:'player'}}:null}};
 const e={target,button:0,isPrimary:true,pointerId:1,clientX:20,clientY:20,preventDefault(){}};
 layout.pointerDown(e);
 assert.equal(layout.gesture?.id,'player');
 layout.pointerMove({...e,clientX:40,clientY:30});
 assert.equal(item.x,20);
 assert.equal(item.y,10);
 layout.pointerEnd(e);
 assert.deepEqual(actions,['save']);
 assert.equal(layout.gesture,null);
});
