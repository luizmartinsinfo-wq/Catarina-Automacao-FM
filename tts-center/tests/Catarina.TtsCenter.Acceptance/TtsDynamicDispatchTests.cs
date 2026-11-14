using System;
using System.Linq;
using Catarina.TtsCenter;

internal static class TtsDynamicDispatchAcceptance
{
    public static void Run()
    {
        static void Check(bool ok,string msg)
        {
            if(!ok)throw new InvalidOperationException(
                "TTS_DYNAMIC_DISPATCH_FAILED: "+msg);
            Console.WriteLine("OK "+msg);
        }
        var cat=TtsProductionCatalogue.CreateTopTenStarter();
        var clock=cat.Recipes.Single(r=>r.Code=="@TTS_AC_HORA");
        var at=new DateTimeOffset(2026,11,13,17,30,20,
            TimeSpan.FromHours(-3));
        var id=Guid.NewGuid();
        var item=new TtsPlaylistOccurrenceForecast(
            id,clock.Code,"acorda-hoje",at);
        var facts=new TtsDynamicPlayoutFacts(id,"acorda-hoje",clock.Code,
            at.AddSeconds(-8));
        TtsDynamicPlayoutSnapshot Now(DateTimeOffset instant) =>
            new(item,instant);
        Check(TtsDynamicDispatchPolicy.Validate(
            clock,facts,Now(at)).Allowed,
            "hora gerada segundos antes ainda é válida dentro do mesmo minuto");
        Check(!TtsDynamicDispatchPolicy.Validate(
            clock,facts,Now(at.AddSeconds(48))).Allowed,
            "virada do minuto invalida locução de hora antiga");
        Check(!TtsDynamicDispatchPolicy.Validate(
            clock,facts,Now(at.AddSeconds(-15))).Allowed,
            "geração futura não pode ser tratada como fala pronta");
        Check(!TtsDynamicDispatchPolicy.Validate(
            clock,facts,Now(at) with
            {Occurrence=item with {PlaylistItemId=Guid.NewGuid()}}).Allowed,
            "nova ocorrência não reaproveita hora da outra entrada");
        Check(!TtsDynamicDispatchPolicy.Validate(
            clock,facts,Now(at) with
            {Occurrence=item with {Removed=true}}).Allowed,
            "cartão removido nunca é autorizado para disparo");

        var weather=cat.Recipes.Single(r=>r.Code=="@TTS_PREVISAO")
            with {Content=TtsRecipeContent.CurrentWeather};
        var weatherItem=item with {Code=weather.Code};
        var observed=facts with
        {
            Code=weather.Code,
            PreparedAt=at.AddSeconds(-30),
            ObservedWeatherAt=at.AddMinutes(-2)
        };
        Check(TtsDynamicDispatchPolicy.Validate(weather,observed,
            new(weatherItem,at)).Allowed,
            "tempo agora com medição recente pode ser anunciado");
        Check(!TtsDynamicDispatchPolicy.Validate(weather,
            observed with {ObservedWeatherAt=at.AddMinutes(-8)},
            new(weatherItem,at)).Allowed,
            "tempo agora sem medição fresca não pode ser anunciado");
        Check(!TtsDynamicDispatchPolicy.Validate(weather,
            observed with {PreparedAt=at.AddMinutes(-4)},
            new(weatherItem,at)).Allowed,
            "texto meteorológico produzido há muito tempo vence");

        var song=cat.Recipes.Single(r=>r.Code=="@TTS_REFRAO")
            with {Content=TtsRecipeContent.PlayingSong};
        var a=Guid.NewGuid();
        var songFacts=facts with
        {
            Code=song.Code,
            ConfirmedPlayingSongId=a
        };
        Check(TtsDynamicDispatchPolicy.Validate(song,songFacts,
            new(item with {Code=song.Code},at,a)).Allowed,
            "música tocando só passa com GUID confirmado no AR");
        Check(!TtsDynamicDispatchPolicy.Validate(song,songFacts,
            new(item with {Code=song.Code},at,Guid.NewGuid())).Allowed,
            "mudança de faixa impede anúncio da música anterior");
        var next=song with {Content=TtsRecipeContent.NextConfirmedSong};
        var nextFacts=songFacts with
        {
            ConfirmedPlayingSongId=default,
            ConfirmedNextSongId=a
        };
        Check(TtsDynamicDispatchPolicy.Validate(next,nextFacts,
            new(item with {Code=song.Code},at,default,a)).Allowed,
            "próxima música somente se continuar confirmada na fila");
        Check(!TtsDynamicDispatchPolicy.Validate(next,nextFacts,
            new(item with {Code=song.Code},at,default,Guid.NewGuid())).Allowed,
            "reordenar próxima música invalida voz antiga");
        Console.WriteLine("TTS_DYNAMIC_DISPATCH_ACCEPTANCE_OK");
    }
}
