'use strict';
// R4P44: a reusable editorial profile per program. The existing prompt editor
// and the existing voice presets remain the single sources of truth.
(()=>{
  const $=id=>document.getElementById(id);
  const suggestions=[
    {pattern:/ac[oó]rda\s+catarina/i, presenter:'Carlos Souza', guide:`O Acórda Catarina é um programa regional matinal da Catarina FM 87,9, de São João do Sul. Voz de Carlos Souza, com presença, energia, proximidade, humor discreto e improviso natural; não soar manso, artificial nem como leitura engessada. Cada prompt corresponde SOMENTE à sua própria fala, nunca ao roteiro inteiro. Na organização completa, trabalhe com os blocos: abertura, Despertai, previsão do tempo com Piter Xóier, apoios e recados, abraços às comunidades, Boletim Rural, virada e encerramento. Abraços somente no bloco próprio; varie os municípios e as comunidades quando houver nomes confirmados. Não crie apoiadores, recados, feriados ou dados do tempo. Varie aberturas e transições sem repetir bordões. Ao chamar Piter Xóier, a fala deve terminar naturalmente em “Bom dia, Piter!” ou “Bom dia!”, sem nada depois. Cite Padre Ezequiel Dal Pozo com pronúncia do Z; Dunet é pronunciada Dunéti. Textos destinados ao TTS: números por extenso. Não leia os títulos de blocos, eles servem apenas à organização. Entregue somente a fala do bloco, pronta para ser narrada.`},
    {pattern:/bom\s+dia\s*(87|oitenta)/i,presenter:'Luiz Antônio Martins',guide:`O Bom Dia 87 é apresentado normalmente por Luiz Antônio Martins, na Catarina FM 87,9. Carlos Souza só participa quando a produção solicitar explicitamente. Fala curta, ágil, natural de locutor ao vivo; evite repetir apresentação, bordões, elogios e agradecimentos a cada bloco. Não anuncie a hora. Quando o objetivo pedir músicas, desanuncie as já tocadas e anuncie a próxima com os dados fornecidos, sem inventar lançamentos ou artistas. Quadros como Mito ou Verdade, horóscopo, esporte, Boletim Policial e previsão com Piter Xóier só quando a pauta do bloco solicitar. Comece ou finalize naturalmente com Catarina FM ou Bom Dia 87; números em algarismos.`},
    {pattern:/chega\s+mais/i,presenter:'Ingrid Sbardelotto Caetano',guide:`O Chega Mais é um programa da tarde apresentado por Ingrid Sbardelotto Caetano, na Catarina FM 87,9. Estilo caloroso, leve, comunicativo e espontâneo de locução ao vivo. Evite dizer o nome Ingrid em todos os blocos; alterne com o nome do programa e da rádio. Varie as entradas, transições, despedidas, elogios e agradecimentos, sem estruturas repetidas. Desanuncie e anuncie as músicas somente quando o objetivo pedir. Quadros como previsão com Piter Xóier, Giro de Notícias, Boletim Policial, Fatos e Boatos e Tech News só quando solicitados. Não invente nomes de apoiadores nem informações factuais; números em algarismos.`}
  ];
  let selected='', dirty=false;
  function ensure(){
    const panel=document.querySelector('.smart-program-panel');
    if(!panel||$('smartProgramProfilePanel'))return;
    const section=document.createElement('section');
    section.id='smartProgramProfilePanel';
    section.className='smart-program-profile';
    section.innerHTML=`<details id="smartProfileDetails"><summary>✦ Perfil editorial do programa · voz e estilo</summary>
      <div class="smart-profile-fields">
        <p class="muted">Defina aqui o jeito de falar de cada programa uma única vez. Todos os prompts dele herdam estas instruções e a voz padrão, mas continuam editáveis individualmente.</p>
        <label>Escolha o programa<select id="smartProfileProgram"></select></label>
        <label>Nome do locutor / personalidade<input id="smartProfilePresenter" maxlength="150" placeholder="Ex.: Carlos Souza"></label>
        <label>Qualidade da redação com OpenAI<select id="smartProfileTextModel"><option value="gpt-6-luna">Luna · econômico, falas simples</option><option value="gpt-6.1-terra">Terra · escrita natural e ágil</option><option value="gpt-6.1-sol">Sol · roteiros mais elaborados</option></select><small>Os modelos têm custos diferentes na API. Essa escolha vale para os prompts do programa que usam OpenAI.</small></label>
        <label>Voz TTS padrão desse programa<select id="smartProfilePreset"></select><small>Selecione uma voz já salva em Locutores TTS (ex.: Iapetus). Um prompt pode usar outra voz própria.</small></label>
        <label>Identidade editorial, quadros, ritmo e estilo<textarea id="smartProfileGuide" rows="9" maxlength="5500" placeholder="Explique como este programa deve soar, sua estrutura e as regras de cada bloco..."></textarea></label>
        <div class="inline"><button type="button" id="smartProfileSuggest">Usar orientação sugerida</button><button class="primary" type="button" id="smartProfileSave">Salvar perfil do programa</button></div>
        <small class="muted" id="smartProfileFeedback">Ao alterar o perfil, as próximas locuções deste programa serão preparadas com as novas regras.</small>
      </div>
    </details>`;
    const list=$('smartProgramList');
    if(list)panel.insertBefore(section,list);else panel.append(section);
  }
  function availableNames(){
    const scripts=(state?.smartScripts||[]).map(s=>s.program).filter(Boolean);
    const saved=(state?.programProfiles||[]).map(p=>p.name).filter(Boolean);
    return [...new Set([...scripts,...saved])].sort((a,b)=>a.localeCompare(b,'pt-BR'));
  }
  function suggestion(name){return suggestions.find(s=>s.pattern.test(name))||null}
  function defaultPreset(name){
    if(!/ac[oó]rda\s+catarina/i.test(name))return '';
    const presets=state?.ttsPresets||[];
    const exact=presets.find(p=>p.provider==='google'&&/iapetus/i.test(p.voice||'')&&/carlos/i.test(p.name||''));
    const voice=presets.find(p=>p.provider==='google'&&/iapetus/i.test(p.voice||''));
    return exact?.id||voice?.id||'';
  }
  function loadProgram(name){
    const profile=(state?.programProfiles||[]).find(p=>p.name?.toLocaleLowerCase('pt-BR')===name.toLocaleLowerCase('pt-BR'));
    const suggested=suggestion(name);
    selected=name;dirty=false;
    $('smartProfileProgram').value=name;
    $('smartProfilePresenter').value=profile?.presenter??suggested?.presenter??'';
    $('smartProfileGuide').value=profile?.guide??suggested?.guide??'';
    $('smartProfileTextModel').value=profile?.textModel||(/ac[oó]rda\s+catarina/i.test(name)?'gpt-6.1-sol':'gpt-6.1-terra');
    $('smartProfilePreset').value=profile?.presetId||defaultPreset(name);
    $('smartProfileFeedback').textContent=profile?'Perfil salvo. Alterações novas precisam ser salvas novamente.':'Sugestão inicial: revise a identidade do programa, confira o locutor e clique em Salvar perfil.';
  }
  function render(){
    ensure();
    if(!$('smartProfileProgram')||!state)return;
    const names=availableNames();
    const selector=$('smartProfileProgram');
    const current=selected&&names.includes(selected)?selected:(names[0]||'');
    selector.innerHTML=names.length?names.map(name=>`<option value="${esc(name)}">${esc(name)}</option>`).join(''):'<option value="">Crie um programa primeiro</option>';
    selector.disabled=!names.length;
    $('smartProfileSave').disabled=!names.length;
    $('smartProfileSuggest').disabled=!names.length||!suggestion(current);
    const currentPreset=$('smartProfilePreset').value;
    $('smartProfilePreset').innerHTML='<option value="">Usar locutor definido para o horário</option>'+
      (state.ttsPresets||[]).filter(p=>p.provider==='google').map(p=>`<option value="${esc(p.id)}">${esc(p.name)} · ${esc(p.voice)} (Google)</option>`).join('');
    if(!dirty||current!==selected){loadProgram(current);}
    else{$('smartProfilePreset').value=currentPreset;$('smartProfileProgram').value=selected;}
    const hint=$('smartPreset')?.closest('label')?.querySelector('small');
    if(hint)hint.textContent='Se não escolher uma voz aqui, o comando usa a voz do perfil do programa ou a definida por horário.';
  }
  const oldRender=renderSmartDJ;
  renderSmartDJ=function(...args){oldRender(...args);render()};
  document.addEventListener('change',e=>{
    if(e.target.id==='smartProfileProgram'){loadProgram(e.target.value);$('smartProfileSuggest').disabled=!suggestion(e.target.value);return}
    if(e.target.closest?.('#smartProgramProfilePanel'))dirty=true;
  });
  document.addEventListener('input',e=>{if(e.target.closest?.('#smartProgramProfilePanel'))dirty=true});
  document.addEventListener('click',async e=>{
    const button=e.target.closest?.('button');if(!button)return;
    if(button.id==='smartProfileSuggest'){
      const model=suggestion(selected);if(!model)return;
      $('smartProfilePresenter').value=model.presenter;
      $('smartProfileGuide').value=model.guide;
      const preset=defaultPreset(selected);if(preset)$('smartProfilePreset').value=preset;
      dirty=true;$('smartProfileDetails').open=true;return;
    }
    if(button.id==='smartProfileSave'){
      if(!selected)return;
      try{
        await busy(button,async()=>{
          await api('smart-program/profile',{profile:{name:selected,presenter:$('smartProfilePresenter').value,guide:$('smartProfileGuide').value,presetId:$('smartProfilePreset').value,textModel:$('smartProfileTextModel').value}});
          dirty=false;
          await refresh();
          $('smartProfileFeedback').textContent='✓ Perfil salvo. Os próximos textos e TTS usarão esta identidade editorial e voz.';
          toast('Perfil editorial de '+selected+' salvo.');
        });
      }catch(err){$('smartProfileFeedback').textContent='Erro: '+err.message;toast(err.message,true)}
    }
  });
})();
