#pragma once
#include <cstddef>
#include <cstdint>

namespace catarina::mix {
// A mixagem nao reserva seis/dez faixas adiantadas: manter apenas uma
// futura, ou duas quando a proxima vinheta/spot curto poderia acabar
// antes de o deck posterior carregar. Esta politica NAO descarta audio.
constexpr std::size_t maximumFutureDecks(std::int64_t nextUsefulMs) noexcept {
    return nextUsefulMs > 0 && nextUsefulMs < 20000 ? 2U : 1U;
}
constexpr bool shouldPrefetchDeck(std::size_t currentIndex,
                                  std::size_t deckCount,
                                  std::int64_t nextUsefulMs) noexcept {
    if (currentIndex >= deckCount) return false;
    return deckCount - currentIndex - 1 < maximumFutureDecks(nextUsefulMs);
}
}  // namespace catarina::mix
