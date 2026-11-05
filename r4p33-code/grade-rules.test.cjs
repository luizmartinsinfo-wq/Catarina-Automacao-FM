const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');

test('painel de regras usa controles independentes e salva ajustes existentes',()=>{
 const js=fs.readFileSync('web/grade-rules.js','utf8');
 const app=fs.readFileSync('web/app.js','utf8');
 const html=fs.readFileSync('web/index.html','utf8');
 for(const key of ['allowCommercialInMusic','allowMusicInCommercial'])assert.match(js,new RegExp(key));
 for(const name of ['ruleCommercialInMusic','ruleMusicInCommercial'])assert.match(js,new RegExp(name));
 assert.match(js,/\.\.\.state\.settings/);
 assert.match(app,/renderGradeRules\(\)/);
 assert.match(html,/grade-rules\.js/);
});
