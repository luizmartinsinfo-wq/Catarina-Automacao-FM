'use strict';

(function installRDSSettings() {
  const grid = document.querySelector('#view-settings .settings-grid');
  if (!grid) return;

  const panel = document.createElement('article');
  panel.className = 'panel';
  panel.id = 'rdsSettingsPanel';
  panel.innerHTML = `
    <div class="panel-head">
      <div><span class="eyebrow">INFORMAÇÕES PARA O STREAMING</span><h2>RDS · nome da música</h2></div>
    </div>
    <form id="rdsSettingsForm" class="form-stack">
      <p class="muted">Ao começar cada música na programação principal, o TXT recebe <strong>ARTISTA - música</strong>. As vinhetas não modificam essa informação.</p>
      <label>Arquivo para configurar no player de streaming
        <code id="rdsFilePath" style="display:block;overflow-wrap:anywhere;user-select:text"></code>
      </label>
      <label class="check-row"><input type="checkbox" id="rdsCommercialEnabled"> Mostrar uma mensagem personalizada durante os intervalos comerciais</label>
      <label>Mensagem dos intervalos comerciais
        <textarea id="rdsCommercialText" rows="2" maxlength="180" placeholder="Ex.: Catarina FM 87,9 - WhatsApp: informe o número"></textarea>
        <small>Escreva o WhatsApp, o slogan ou outro aviso. O TXT terá apenas essa mensagem durante o intervalo; a próxima música atualizará o título novamente.</small>
      </label>
      <button class="primary" type="submit">Salvar RDS</button>
    </form>`;
  grid.appendChild(panel);

  const previousRenderSettings = renderSettings;
  renderSettings = function () {
    previousRenderSettings();
    const settings = state?.settings || {};
    $('rdsCommercialEnabled').checked = !!settings.rdsCommercialEnabled;
    $('rdsCommercialText').value = settings.rdsCommercialText || '';
    $('rdsCommercialText').disabled = !settings.rdsCommercialEnabled;
    const folder = String(server?.rdsFolder || 'RDS').replace(/[\\/]$/, '');
    $('rdsFilePath').textContent = folder + (folder.includes('\\') ? '\\' : '/') + 'musica_atual.txt';
  };

  $('rdsCommercialEnabled').addEventListener('change', () => {
    $('rdsCommercialText').disabled = !$('rdsCommercialEnabled').checked;
  });
  $('rdsSettingsForm').addEventListener('submit', async event => {
    event.preventDefault();
    const text = $('rdsCommercialText').value.replace(/\s+/g, ' ').trim();
    const enabled = $('rdsCommercialEnabled').checked;
    if (enabled && !text) {
      toast('Escreva a mensagem do intervalo ou desative a opção.', true);
      return;
    }
    await busy(event.submitter, async () => {
      await change('settings', {
        ...state.settings,
        rdsCommercialEnabled: enabled,
        rdsCommercialText: text
      });
      toast('Mensagem RDS salva. Ela aparecerá no próximo intervalo comercial.');
    });
  });
})();
