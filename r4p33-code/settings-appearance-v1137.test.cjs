'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const web=name=>fs.readFileSync(path.join(__dirname,'web',name),'utf8');

test('a interface carrega a personalização e a organização após os módulos existentes',()=>{
 const html=web('index.html');
 assert(html.lastIndexOf('/theme-manager-v1137.js')>html.lastIndexOf('/native-program-official.js'));
 assert(html.lastIndexOf('/settings-hub-v1137.js')>html.lastIndexOf('/theme-manager-v1137.js'));
 assert(html.includes('/theme-v1137.css'));
});

test('temas predefinidos, cores independentes, favoritos e restaurar padrão',()=>{
 const code=web('theme-manager-v1137.js'),css=web('theme-v1137.css');
 for(const preset of ['original','azul','verde','grafite','claro'])assert.match(code,new RegExp('\\b'+preset+':\\{'));
 for(const field of ['queue','carts','files','mixer','play','next','pause','center'])assert(code.includes("'"+field+"'"));
 for(const id of ['themeFavoriteName','themeFavoriteList','themeSaveFavorite','themeApplyFavorite','themeRemoveFavorite','themeRestoreOriginal'])assert(code.includes(id));
 assert.match(code,/classList\.toggle\('catarina-theme-active'/);
 assert.match(css,/html\.catarina-theme-active/);
 assert.match(css,/\.v56-command-play/);
 assert.doesNotMatch(css,/\.v56-command-stop\s*\{/);
});

test('ajustes agrupados sem apagar nem duplicar formulários e códigos existentes',()=>{
 const code=web('settings-hub-v1137.js');
 for(const group of ['appearance','folders','audio','program','voices','system'])assert(code.includes("['"+group+"'"));
 for(const area of ['.folders-panel','.studio-folder-settings','.explorer-admin-settings','.media-default-paths','.folder-icon-settings'])assert(code.includes(area));
 assert.match(code,/pane\.append\(panel\)/);
 assert.match(code,/pane\.hidden=!active/);
 assert.match(code,/showView\(btn\.dataset\.hubView\)/);
});

test('a engrenagem mantém descrição acessível e texto não ocupa espaço',()=>{
 assert.match(web('studio-menu-v47.js'),/aria-label','Abrir navegação e Ajustes'/);
 assert.match(web('theme-v1137.css'),/#studioMenuToggle>span:last-child\s*\{\s*display:none!important/);
});
