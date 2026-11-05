'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs');
const vm=require('node:vm');
const test=require('node:test');

const source=fs.readFileSync('web/studio-layout.js','utf8');
const css=fs.readFileSync('web/studio-tweaks-v11310.css','utf8');
const createLayout=()=>vm.runInNewContext(source+'\nnew StudioPanelLayout()',{
 window:{scrollY:0},setTimeout,clearTimeout
});

test('cinco paineis ficam dentro da altura e largura disponiveis',()=>{
 for(const [w,h]of [[1350,650],[1000,430],[820,560],[540,570],[300,270]]){
  const layout=createLayout();layout.canvas={clientWidth:w,clientHeight:h};
  const panels=layout.viewportPreset();
  assert.equal(panels.length,5);
  assert.equal(new Set(panels.map(p=>p.id)).size,5);
  for(const p of panels){
   assert.ok(p.x>=0&&p.y>=0&&p.width>0&&p.height>0,JSON.stringify(p));
   assert.ok(p.x+p.width<=w&&p.y+p.height<=h,JSON.stringify({w,h,p}));
  }
 }
});

test('layouts antigos muito altos se adaptam sem mudar os dados salvos',()=>{
 const layout=createLayout();layout.canvas={clientWidth:1200,clientHeight:560};
 layout.layout={width:1200,panels:layout.viewportPreset()};
 layout.layout.panels[3].y=840;
 const oldY=layout.layout.panels[3].y,rects=layout.geometry();
 assert.equal(oldY,layout.layout.panels[3].y);
 assert.ok(rects.every(p=>p.y+p.height<=560));
});

test('arrastar a borda inferior nao aumenta altura da pagina',()=>{
 const layout=createLayout();layout.canvas={clientWidth:1200,clientHeight:580};
 layout.layout={width:1200,panels:layout.viewportPreset()};
 const p=layout.layout.panels.find(p=>p.id==='queue');
 layout.gesture={pointerId:7,id:'queue',startX:0,startY:0,scrollY:0,rect:{...p},direction:'s',moved:false};
 layout.apply=()=>{};
 layout.pointerMove({pointerId:7,clientX:0,clientY:10000,preventDefault(){}});
 assert.ok(p.y+p.height<=580);
});

test('barra principal some apenas no Estudio; listas internas mantem rolagem',()=>{
 assert.match(css,/body\[data-view="studio"\]\s*\{height:100dvh;overflow:hidden\}/);
 assert.match(css,/body\[data-view="studio"\] #studioCanvas\s*\{/);
 assert.match(css,/\.queue-list\s*\{\s*flex:1 1 auto;min-height:0;overflow:auto/);
 assert.match(css,/\.studio-canvas:not\(\.layout-custom\)\.?.*\.console-layout/s);
});
