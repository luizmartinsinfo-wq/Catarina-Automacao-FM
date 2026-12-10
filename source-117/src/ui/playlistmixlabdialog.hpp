#pragma once
#include "timeline.hpp"
#include <vector>
class QWidget;
class QMediaPlayer;
class QAudioOutput;

// Ensaio modal e ISOLADO da timeline. Nenhuma edicao nem comando PLAY/STOP no AR.
void showPlaylistMixLab(QWidget* parent,QMediaPlayer* arPlayer,QAudioOutput* arOutput,
                        const std::vector<catarina::Item>& selectedItems);
