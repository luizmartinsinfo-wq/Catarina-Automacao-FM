#pragma once
#include <QString>
// Gera um WAV por requisicao da GRADE. Nunca altera o AR.
// Codigo de saida 0 apenas com arquivo WAV e manifesto validados.
int runCatarinaTtsJob(const QString& path,bool validateOnly=false);
