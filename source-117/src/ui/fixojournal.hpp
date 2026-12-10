#pragma once

#include <QString>
#include <set>
#include <string>

// Registro duravel do FIXO independente do player. A reserva de um horario
// e publicada antes do corte de audio (sem promessa de recuperacao automatica).
class FixoJournal final {
public:
    static bool load(const QString& file, std::set<std::string>& registeredSlots, QString& error);
    // Verify the exact reservation made by another process before adopting
    // an already dispatched FIXO. Never create a second reservation.
    static bool matchesReservation(const QString& file,const QString& slot,
                                   const QString& blockId,const QString& reason,QString& error);
    // Falha e colisao com outra instancia nunca provocam uma segunda reserva.
    static bool reserve(const QString& file, const QString& slot,
                        const QString& blockId, const QString& reason,
                        std::set<std::string>& registeredSlots, QString& error);
};
