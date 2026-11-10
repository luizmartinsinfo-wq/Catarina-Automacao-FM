# TRANSIÇÃO POR MARCADOR ABSOLUTO
# O ponto TRANSIÇÃO salvo no Catarina Marcadores passa a comandar de verdade
# o instante de entrada do próximo áudio. FINAL continua definindo o término.
# Sem marcador explícito, mantém o comportamento anterior por categoria.

def must_transition(text, old, new, label):
    if old not in text:
        raise SystemExit(label + " não encontrado")
    return text.replace(old, new, 1)

policy_file = root / "Services" / "CueTransitionPolicy.cs"
policy_file.write_text(r'''namespace Catarina.Native.Services;

public readonly record struct CueTransitionTrigger(
    bool Ready, double WindowSeconds, bool UsesMarker);

public static class CueTransitionPolicy
{
    public static CueTransitionTrigger Evaluate(
        AudioCueProfile rawCue,
        double sourcePositionSeconds,
        double effectiveEndSeconds,
        double fallbackRemainingSeconds,
        double fallbackTriggerSeconds)
    {
        sourcePositionSeconds = double.IsFinite(sourcePositionSeconds)
            ? Math.Max(0, sourcePositionSeconds) : 0;
        effectiveEndSeconds = double.IsFinite(effectiveEndSeconds)
            ? Math.Max(0, effectiveEndSeconds) : 0;
        fallbackRemainingSeconds = double.IsFinite(fallbackRemainingSeconds)
            ? Math.Max(0, fallbackRemainingSeconds) : double.PositiveInfinity;
        fallbackTriggerSeconds = double.IsFinite(fallbackTriggerSeconds)
            ? Math.Max(0, fallbackTriggerSeconds) : 0;

        var marker = rawCue is not null && double.IsFinite(rawCue.TransitionStartSeconds)
            ? rawCue.TransitionStartSeconds : 0;

        // TransitionStartSeconds == 0 significa "não definido".
        // Qualquer valor positivo até o FINAL é uma decisão explícita do operador.
        if (marker > 0 && effectiveEndSeconds > 0 &&
            marker <= effectiveEndSeconds + 0.02)
        {
            marker = Math.Clamp(marker, 0, effectiveEndSeconds);
            var window = Math.Max(0, effectiveEndSeconds - marker);
            return new CueTransitionTrigger(
                sourcePositionSeconds + 0.015 >= marker,
                window,
                true);
        }

        return new CueTransitionTrigger(
            fallbackTriggerSeconds > 0 &&
            fallbackRemainingSeconds <= fallbackTriggerSeconds,
            fallbackTriggerSeconds,
            false);
    }
}
''', encoding="utf-8")

engine_file = root / "Services" / "StudioPlaybackEngine.cs"
engine = engine_file.read_text(encoding="utf-8")

engine = must_transition(engine,
'''    public double RemainingSeconds
    {
        get
        {
            lock (_sync)
            {
                if (_reader is null) return double.PositiveInfinity;
                if (_continuousLoop) return double.PositiveInfinity;
                var end = _effectiveEnd > TimeSpan.Zero ? _effectiveEnd : _reader.TotalTime;
                return Math.Max(0, (end - _reader.CurrentTime).TotalSeconds
                    - _tailSilenceSeconds);
            }
        }
    }
''',
'''    public double RemainingSeconds
    {
        get
        {
            lock (_sync)
            {
                if (_reader is null) return double.PositiveInfinity;
                if (_continuousLoop) return double.PositiveInfinity;
                var end = _effectiveEnd > TimeSpan.Zero ? _effectiveEnd : _reader.TotalTime;
                return Math.Max(0, (end - _reader.CurrentTime).TotalSeconds
                    - _tailSilenceSeconds);
            }
        }
    }

    public double SourcePositionSeconds
    {
        get
        {
            lock (_sync)
                return _reader is null ? double.NaN : _reader.CurrentTime.TotalSeconds;
        }
    }

    public double EffectiveEndSeconds
    {
        get
        {
            lock (_sync)
            {
                if (_reader is null) return double.NaN;
                var end = _effectiveEnd > TimeSpan.Zero ? _effectiveEnd : _reader.TotalTime;
                return end.TotalSeconds;
            }
        }
    }
''',
"posição absoluta do deck")

old_condition='''            else if (!_deferTransition && _current?.Loop != true &&
                     PauseMarkerPolicy.MayPreload(_current, nextEnabled) &&
                     _currentDeck.IsActive &&
                     _currentDeck.RemainingSeconds <= AudioTransitionPolicy.Decide(
                         _current, nextEnabled!, _audioTransitions).TriggerSeconds &&
                     AudioTransitionPolicy.Decide(_current,
                         nextEnabled!, _audioTransitions).TriggerSeconds > 0)
            {
                var idle = ReferenceEquals(_currentDeck, _airA) ? _airB : _airA;'''

new_condition='''            else if (!_deferTransition && _current?.Loop != true &&
                     PauseMarkerPolicy.MayPreload(_current, nextEnabled) &&
                     _currentDeck.IsActive &&
                     TransitionReady(_current!, nextEnabled!, _currentDeck, out _))
            {
                var idle = ReferenceEquals(_currentDeck, _airA) ? _airB : _airA;'''
engine = must_transition(engine, old_condition, new_condition, "gatilho antigo de transição")

old_decision='''                        var decision = AudioTransitionPolicy.Decide(_current, candidate, _audioTransitions);
                        var style = decision.Style;'''
new_decision='''                        var outgoing = _current!;
                        var decision = AudioTransitionPolicy.Decide(outgoing, candidate, _audioTransitions);
                        TransitionReady(outgoing, candidate, _currentDeck, out var transitionWindow);
                        var style = decision.Style;'''
engine = must_transition(engine, old_decision, new_decision, "decisão da transição")

old_fade='''                        _fadeDuration = style == TransitionStyle.Crossfade
                            ? TransitionFadePolicy.Duration(decision.TriggerSeconds, idle.RemainingSeconds)
                            : Math.Min(decision.TriggerSeconds,
                                Math.Max(0.05, idle.RemainingSeconds / 2));'''
new_fade='''                        var requestedWindow = transitionWindow.UsesMarker
                            ? transitionWindow.WindowSeconds
                            : decision.TriggerSeconds;
                        _fadeDuration = style == TransitionStyle.Crossfade
                            ? TransitionFadePolicy.Duration(requestedWindow, idle.RemainingSeconds)
                            : Math.Min(Math.Max(0.05, requestedWindow),
                                Math.Max(0.05, idle.RemainingSeconds / 2));'''
engine = must_transition(engine, old_fade, new_fade, "duração da transição")

anchor='''    private void ResetAirDecks()
    {'''
helper='''    private bool TransitionReady(QueueEntry outgoing, QueueEntry incoming,
        AudioDeck deck, out CueTransitionTrigger trigger)
    {
        var decision = AudioTransitionPolicy.Decide(outgoing, incoming, _audioTransitions);
        var rawCue = AudioCueProfileStore.Get(outgoing.Path);
        trigger = CueTransitionPolicy.Evaluate(
            rawCue,
            deck.SourcePositionSeconds,
            deck.EffectiveEndSeconds,
            deck.RemainingSeconds,
            decision.TriggerSeconds);
        return trigger.Ready;
    }

'''
if anchor not in engine:
    raise SystemExit("âncora ResetAirDecks não encontrada")
engine = engine.replace(anchor, helper + anchor, 1)
engine_file.write_text(engine, encoding="utf-8")

print("V40: marcador TRANSIÇÃO agora governa o gatilho real do AR.")
