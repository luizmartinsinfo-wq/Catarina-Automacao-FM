const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');

const source=name=>fs.readFileSync(path.join(__dirname,name),'utf8');

test('Catarina MAPA owns commercial insertion and creation, automation keeps code registry and TTS',()=>{
 const html=source('web/index.html');
 assert.match(html,/id="commercialRegistryPanel"/);
 assert.match(html,/id="newCommercialGroup"/);
 assert.doesNotMatch(html,/id="newCampaign"/);
 assert.doesNotMatch(html,/id="campaignDialog"/);
 assert.doesNotMatch(html,/id="planThisCommercial"/);
 assert.match(html,/id="legacyCampaignArchive"/);
 assert.match(html,/id="mapPlanEnabled"/);
 assert.match(html,/id="ttsForm"/);
 assert.match(source('web/settings-hub-v1137.js'),/Comerciais C000–C999/);
 assert.doesNotMatch(source('web/codes.js'),/function openCampaign|function insertionTimes/);
});

test('MAPA keeps external scheduling but future blocks can be edited with TXT backup',()=>{
 const editor=source('web/txt-block-editor.js'),queue=source('web/programming.js');
 assert.doesNotMatch(editor,/if\(block\.source==='MAPA'\).*return/);
 assert.doesNotMatch(queue,/disabled title="Edite no Catarina MAPA"/);
 assert.match(editor,/api\('plan-block\/edit'/);
 assert.match(queue,/editable=Date\.parse\(block\.at\)/);
});

test('new manual scheduling does not add commercial audio; legacy commercial schedules remain removable',()=>{
 const app=source('web/app.js');
 assert.match(app,/function commercialScheduleReference/);
 assert.match(app,/blockTracks\.some\(commercialScheduleReference\)/);
 assert.match(app,/data-remove-schedule/);
 assert.match(source('commercials.go'),/if st\.Settings\.MapPlanEnabled\s*\{\s*return nil/);
 assert.match(source('model.go'),/txtMap \|\| st\.Settings\.MapPlanEnabled/);
});
