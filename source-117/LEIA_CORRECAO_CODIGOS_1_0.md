# Correção de manutenção — Catarina Automação FM 1.0.0

Aceita números como primeiro caractere dos códigos de pasta e áudio (por exemplo, 9DAD, 87FM, 2026). Mantém os limites anteriores: pasta 1–10 caracteres, áudio 2–16; demais caracteres e reservas comerciais permanecem inalterados. Não modifica o formato do cadastro, os arquivos de áudio, o motor de reprodução ou o instalador publicado.

Seis testes do núcleo C++ (GUI desativada, Linux) aprovados: GradeMapaTxtReader, AcervoV06, GradeMapaStagingV07, CadastroManualPastasV08, CargaDiretaV09, RodizioComercialV091. O teste CadastroManualPastasV08 agora cobre códigos iniciados por números, geração automática, alteração, persistência e resolução de TXT diário e semanal. Ainda não compilado ou validado no Windows. Aguardar autorização para gerar executável/instalador atualizado.
