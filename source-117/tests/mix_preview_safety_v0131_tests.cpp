#include "mix_preview_safety.hpp"
#include <cstdlib>
#include <iostream>
using namespace catarina::mix;
static void expect(bool condition) {if(!condition)std::abort();}
int main() {
    expect(previewOutputGate(false,true,false)==PreviewOutputGate::SeparateDevice);
    expect(previewOutputAllowed(previewOutputGate(false,true,false)));
    expect(previewOutputGate(true,true,true)==PreviewOutputGate::SharedArPlaying);
    expect(!previewOutputAllowed(previewOutputGate(true,true,true)));
    expect(previewOutputGate(true,false,false)==PreviewOutputGate::SharedNeedsConsent);
    expect(!previewOutputAllowed(previewOutputGate(true,false,false)));
    expect(previewOutputGate(true,false,true)==PreviewOutputGate::SharedAuthorized);
    expect(previewOutputAllowed(previewOutputGate(true,false,true)));
    // Se o AR volta a tocar, a permissao compartilhada e revogada.
    expect(!previewOutputAllowed(previewOutputGate(true,true,true)));
    std::cout << "Gate compartilhado V0.13.1: OK\n";
}
