namespace Catarina.TtsCenter;

public sealed record TtsProgramAirtime(
    bool Enabled = false, int StartHour = 0, int StartMinute = 0,
    int EndHour = 0, int EndMinute = 0)
{
    public bool Valid => StartHour is >=0 and <=23 && EndHour is >=0 and <=23
        && StartMinute is >=0 and <=59 && EndMinute is >=0 and <=59;

    public bool Contains(DateTimeOffset localTime)
    {
        if (!Enabled || !Valid) return false;
        var now=localTime.Hour*60+localTime.Minute;
        var from=StartHour*60+StartMinute;
        var until=EndHour*60+EndMinute;
        if (from==until) return true;
        return from<until ? now>=from && now<until
                          : now>=from || now<until;
    }
}

public sealed record TtsOnAirClockCue(
    string ProgramId, string VoiceId, string Code,
    DateTimeOffset Minute, DateTimeOffset ExpiresAt, string Text)
{
    public bool IsFresh(DateTimeOffset actualTime) =>
        actualTime>=Minute && actualTime<ExpiresAt;
}

public static class TtsOnAirClockPlanner
{
    public static TtsOnAirClockCue? Prepare(TtsProductionCatalogue catalogue,
        string code,DateTimeOffset stationLocalNow)
    {
        var recipe=TtsRecipeRules.GetByCode(catalogue,code);
        if (!recipe.Enabled || recipe.Content!=TtsRecipeContent.CurrentClock ||
            recipe.Trigger!=TtsRecipeTrigger.PlaylistCode) return null;
        var program=catalogue.Programs.Single(p=>p.Id.Equals(
            recipe.ProgramId,StringComparison.OrdinalIgnoreCase));
        if (program.Airtime?.Contains(stationLocalNow)!=true) return null;
        var preset=catalogue.Presets.Single(p=>p.Id.Equals(
            recipe.PresetId,StringComparison.OrdinalIgnoreCase));
        var voice=catalogue.Voices.Single(v=>v.Enabled && v.Id.Equals(
            preset.VoiceId,StringComparison.OrdinalIgnoreCase));
        var minute=new DateTimeOffset(stationLocalNow.Year,stationLocalNow.Month,
            stationLocalNow.Day,stationLocalNow.Hour,stationLocalNow.Minute,
            0,stationLocalNow.Offset);
        var speech=ClockSpeech(stationLocalNow.Hour,stationLocalNow.Minute);
        return new(program.Id,voice.Id,code,minute,minute.AddMinutes(1),speech);
    }

    public static string ClockSpeech(int hour,int minute)
    {
        if(hour is <0 or >23 || minute is <0 or >59)
            throw new ArgumentOutOfRangeException(nameof(hour));
        var hh=hour switch {0=>"meia-noite",12=>"meio-dia",
            1=>"uma hora",2=>"duas horas",21=>"vinte e uma horas",
            22=>"vinte e duas horas",_=>Words(hour)+" horas"};
        var mm=minute==0 ? " em ponto" :
            " e "+Words(minute)+(minute==1?" minuto":" minutos");
        var verb=hour is 0 or 1 or 12 ? "é " : "são ";
        return "Agora, na Catarina FM, "+verb+hh+mm+".";
    }

    private static string Words(int n)
    {
        var low="zero,um,dois,três,quatro,cinco,seis,sete,oito,nove,dez,onze,doze,treze,quatorze,quinze".Split(',');
        var high=("dezes"+"seis,dezes"+"sete,de"+"zoito,de"+"zenove").Split(',');
        var tens="zero,dez,vinte,trinta,quarenta,cinquenta".Split(',');
        if(n<16)return low[n];
        if(n<20)return high[n-16];
        return tens[n/10]+(n%10==0?"":" e "+low[n%10]);
    }

    public static bool CanDispatch(TtsProductionCatalogue catalogue,
        TtsOnAirClockCue cue,DateTimeOffset actualStationTime)
    {
        if(!cue.IsFresh(actualStationTime)) return false;
        var current=Prepare(catalogue,cue.Code,actualStationTime);
        return current is not null && current.Minute==cue.Minute &&
            current.ProgramId==cue.ProgramId && current.VoiceId==cue.VoiceId &&
            current.Text==cue.Text;
    }
}
