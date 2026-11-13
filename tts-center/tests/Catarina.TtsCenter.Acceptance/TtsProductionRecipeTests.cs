using System.Text.Json;
using Catarina.TtsCenter;

internal static class TtsProductionRecipeAcceptance
{
    public static void Run()
    {
        static void Check(bool condition,string label)
        {
            if(!condition) throw new InvalidOperationException("RECIPE_TEST_FAIL: "+label);
            Console.WriteLine("OK "+label);
        }
        var c=TtsProductionCatalogue.CreateTopTenStarter();
        Check(c.Validate().Count==0,"catálogo com códigos e rotinas TTS válidos");
        var horoscope=c.Recipes.Where(x=>x.Id.StartsWith("horos_"))
            .OrderBy(x=>x.Code).ToArray();
        Check(horoscope.Length==3 &&
              horoscope.Select(x=>x.Code).Distinct().Count()==3 &&
              horoscope.All(x=>x.Output==TtsRecipeOutput.VoiceOnly) &&
              horoscope.All(x=>!x.Enabled),
            "horóscopo A/B/C em códigos exclusivos, inativos até habilitar");
        Check(horoscope[0].ResearchInstructions!.Contains(
                  "Áries, Touro, Gêmeos, Câncer") &&
              horoscope[1].ResearchInstructions!.Contains(
                  "Leão, Virgem, Libra, Escorpião") &&
              horoscope[2].ResearchInstructions!.Contains(
                  "Sagitário, Capricórnio, Aquário, Peixes"),
            "cada parte do horóscopo mantém os signos corretos");
        var pre=c.Recipes.Single(x=>x.Code=="@TTS_PREVISAO");
        var local=new DateTimeOffset(2026,11,13,7,5,0,TimeSpan.FromHours(-3));
        Check(TtsRecipeRules.PlanDailyEdition(pre,local)==null,
            "rotina diária desabilitada não dispara sozinha");
        var enabled=pre with { Enabled=true };
        var before=TtsRecipeRules.PlanDailyEdition(enabled,local)!;
        Check(before.Code=="@TTS_PREVISAO" &&
              before.PlannedFor.Hour==7 && before.PlannedFor.Minute==50 &&
              before.PrepareNotBefore.Hour==7 && before.PrepareNotBefore.Minute==0 &&
              before.ReadyForPreparation,
            "preparação diária começa antes do programa com janela explícita");
        var previous=new DateTimeOffset(2026,11,12,7,5,0,TimeSpan.FromHours(-3));
        var previousEdition=TtsRecipeRules.PlanDailyEdition(enabled,previous)!;
        Check(before.EditionId!=previousEdition.EditionId,
            "edição de ontem não se confunde com a de hoje");
        var tooEarly=TtsRecipeRules.PlanDailyEdition(enabled,
            new DateTimeOffset(2026,11,13,6,50,0,TimeSpan.FromHours(-3)))!;
        Check(!tooEarly.ReadyForPreparation,
            "não gera antes da janela do dia");
        var expired=TtsRecipeRules.PlanDailyEdition(enabled,
            new DateTimeOffset(2026,11,13,10,0,0,TimeSpan.FromHours(-3)))!;
        Check(!expired.ReadyForPreparation,
            "rotina vencida não dispara horas depois");
        Check(TtsRecipeRules.GetByCode(c,"@tts_horos_a").Id=="horos_a",
            "código identifica o quadro sem depender do título");
        Check(c.Recipes.Single(x=>x.Code=="@TTS_HORA_CERTA").NeedsExactClock &&
              c.Recipes.Single(x=>x.Code=="@TTS_REFRAO").NeedsCurrentArState,
            "hora certa precisa relógio do disparo e anúncio musical depende do AR");
        var invalid=c.Recipes.Single(x=>x.Code=="@TTS_HORA_CERTA")
            with { Enabled=true,Trigger=TtsRecipeTrigger.EveryDay };
        c.Recipes.Add(invalid with {Id="other_clock",Code="@TTS_CLOCK_X"});
        Check(c.Validate().Any(x=>x.Contains("Hora certa")),
            "proíbe pré-gerar áudio de hora certa horas antes");
        c.Recipes.RemoveAt(c.Recipes.Count-1);
        c.Recipes.Add(pre with {Id="duplicated",Code="@TTS_PREVISAO"});
        Check(c.Validate().Any(x=>x.Contains("duplicado")),
            "não permite dois quadros com mesmo código");
        c.Recipes.RemoveAt(c.Recipes.Count-1);
        var roundTrip=TtsProductionCatalogue.ImportJson(TtsProductionCatalogue.ExportJson(c));
        Check(roundTrip.Recipes.Count==c.Recipes.Count &&
              roundTrip.Recipes.Single(x=>x.Code=="@TTS_HOROS_A")
                  .ResearchInstructions!.Contains("Gêmeos"),
            "códigos e instruções persistem no JSON sem exigir novo cadastro");
        var ac=c.Programs.Single(p=>p.Id=="acorda_catarina");
        Check(ac.DefaultVoiceId=="carlos-souza" &&
              ac.Airtime?.Contains(new DateTimeOffset(2026,11,13,5,0,0,
                  TimeSpan.FromHours(-3)))==true &&
              ac.Airtime?.Contains(new DateTimeOffset(2026,11,13,7,59,0,
                  TimeSpan.FromHours(-3)))==true &&
              ac.Airtime?.Contains(new DateTimeOffset(2026,11,13,8,0,0,
                  TimeSpan.FromHours(-3)))==false,
            "Carlos Souza comanda Acorda Catarina das 05h inclusive às 08h exclusive");
        var acClock=c.Recipes.Single(r=>r.Code=="@TTS_AC_HORA");
        Check(!acClock.Enabled && acClock.ProgramId=="acorda_catarina",
            "comando de hora certa do Acorda cadastrado e desativado para homologação");
        var acIndex=c.Recipes.FindIndex(r=>r.Id==acClock.Id);
        c.Recipes[acIndex]=acClock with {Enabled=true};
        var localTime=new DateTimeOffset(2026,11,13,6,12,0,
            TimeSpan.FromHours(-3));
        var cue=TtsOnAirClockPlanner.Prepare(c,"@TTS_AC_HORA",localTime);
        Check(cue is not null && cue.VoiceId=="carlos-souza" &&
              cue.Text.Contains("seis horas e doze minutos") &&
              TtsOnAirClockPlanner.CanDispatch(c,cue,localTime.AddSeconds(25)),
            "hora certa usa Carlos e horário real do instante do disparo");
        Check(!TtsOnAirClockPlanner.CanDispatch(c,cue!,localTime.AddMinutes(1)),
            "não reproduz hora antiga se a grade atrasar um minuto");
        Check(TtsOnAirClockPlanner.Prepare(c,"@TTS_AC_HORA",
            new DateTimeOffset(2026,11,13,4,59,0,TimeSpan.FromHours(-3)))==null &&
              TtsOnAirClockPlanner.Prepare(c,"@TTS_AC_HORA",
            new DateTimeOffset(2026,11,13,8,0,0,TimeSpan.FromHours(-3)))==null,
            "hora do Acorda não invade programas anteriores ou posteriores");
        Check(c.Validate().Count==0,
            "habilitar a receita de hora certa não altera a grade nem invalida o catálogo");
        Console.WriteLine("TTS_PRODUCTION_RECIPE_ACCEPTANCE_OK");
    }
}
