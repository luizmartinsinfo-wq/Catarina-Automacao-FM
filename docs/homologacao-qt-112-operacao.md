# Catarina 1.0.12 — candidato de homologação

Base: 1.0.11 compilada com sucesso; não alterar a versão estável.

## Alterações propostas neste patch
- Leitura MAPA por Cnnn, códigos livres, nomes sem/com extensão, CSV, nomes entre aspas, e múltiplas pastas comerciais registradas; preservar vigência/rodízio. Arquivos devem estar indexados no acervo; não escolher nomes ambíguos.
- Reparar a observação do worker TXT; recriar GRADE diária ausente após conciliar a fonte; aceitar prefixo Grade. Modelo semanal: atualizar linhas futuras alteradas/adicionadas somente no TXT comprovadamente gerado pelo Automação e ainda intacto; não sobrescrever publicação Maker ou exclusões implícitas. Backup antes da escrita.
- Comprovação no diretório de instalação (dist local é exceção), sem mover registros existentes.
- Rotas AR, PRE e botoneira persistentes por ID; proteger desconexão.
- Altura 25–200 px, controle TTS separado, modo compacto.
- Recarregar texto da leitura mesmo com Mini Playlist aberta; não sobrescrever edição local.
- Exportar GRADES/TTS_ATALHOS.json sem dados privados; o Maker ainda precisa consumir o manifesto.
- Checkpoint de reprodução a cada segundo e posição do deck ativo. **Retomada automática do mesmo áudio ainda não implementada**, manter recuperação segura antiga até testar seek e registro de execução.

## Testes exigidos no notebook (fora do AR)
MAPA: C001, 9DAD, rodízio, vigência, nome exato/ambíguo, ausência, arquivos com extensão, pasta cadastrada. GRADE: apagar TXT, modificar modelo, virada do dia, preservar o arquivo publicado pelo Maker, histórico, TTS e NO AR. Áudio: reinício, USB desconectada/reconectada, verificar ausência de roteamento para AR. Interface: altura mínima, texto em edição, mini playlist aberta. Maker: manifesto disponível, importação a implementar. Não instalar na estação no ar antes da homologação.

## Pendências explícitas
- Retomada automática com seek no mesmo arquivo, mixagem, comprovação sem duplicar, FIXO e streaming.
- Consumidor do manifesto no Catarina Maker e integração completa com Catarina Mídia (configuração de códigos/pastas).
- Modelos que conflitem com uma publicação externa ou removam blocos inteiros: preservar arquivo externo e exigir política de conflito.
- Reconhecimento de arquivo recém-copiado antes da indexação do acervo.
