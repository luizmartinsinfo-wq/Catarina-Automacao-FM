#pragma once
// Decisao pura, testavel, para a previa que usa placa tambem escolhida no AR.
// Nao opera o player. A confirmacao de desligamento fisico e decisao do operador.
namespace catarina::mix {
enum class PreviewOutputGate { SeparateDevice, SharedNeedsConsent, SharedArPlaying, SharedAuthorized };
inline PreviewOutputGate previewOutputGate(bool sameDevice, bool arPlaying, bool consent) {
    if(!sameDevice)return PreviewOutputGate::SeparateDevice;
    if(arPlaying)return PreviewOutputGate::SharedArPlaying;
    return consent?PreviewOutputGate::SharedAuthorized:PreviewOutputGate::SharedNeedsConsent;
}
inline bool previewOutputAllowed(PreviewOutputGate gate) {
    return gate==PreviewOutputGate::SeparateDevice||gate==PreviewOutputGate::SharedAuthorized;
}
} // namespace catarina::mix
