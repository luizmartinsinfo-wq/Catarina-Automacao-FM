REV6.14.6D - CORREÇÃO A

Corrigida a linha 57 de src/ui/file_visual_bed.hpp em editFolderFx: form->addRow passou para form.addRow, pois form é objeto QFormLayout. O uso de -> em editBed permanece correto (ponteiro). Nenhuma outra alteração no código.

Extraia sobre a pasta de código-fonte da REV6.14.6D e execute GERAR_EXE_WINDOWS.bat. Não extraia sobre a instalação em operação. A compilação completa Qt/Windows continua pendente.
