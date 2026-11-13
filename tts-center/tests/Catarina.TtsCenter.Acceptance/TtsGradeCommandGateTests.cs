using System;
using System.Linq;
using Catarina.TtsCenter;

internal static class TtsGradeCommandGateAcceptance
{
    public static void Run()
    {
        static void Check(bool valid,string reason)
        {
            if(!valid)throw new InvalidOperationException(
                "TTS_GRADE_DROP_GATE_FAILED: "+reason);
            Console.WriteLine("OK "+reason);
        }

        var catalogue=TtsProductionCatalogue.CreateTopTenStarter();
        var clock=catalogue.Recipes.Single(r=>r.Code=="@TTS_AC_HORA");
        Check(!TtsGradeCommandGate.TryAuthorize(catalogue,clock.Code,
            out _,out var disabledReason) &&
            disabledReason.Contains("desativado",StringComparison.OrdinalIgnoreCase),
            "comando desligado não pode ser arrastado como se estivesse ativo");

        var index=catalogue.Recipes.FindIndex(r=>r.Id==clock.Id);
        catalogue.Recipes[index]=clock with {Enabled=true};
        Check(TtsGradeCommandGate.TryAuthorize(catalogue,clock.Code,
            out var offer,out _) &&
            offer?.RecipeId==clock.Id &&
            offer.Code==clock.Code && offer.NeedsLiveFacts,
            "comando da grade validado pela identidade da receita e pela hora dinâmica");
        Check(TtsGradeCommandGate.TryAuthorize(catalogue,
            clock.Code.ToLowerInvariant(),out var lower,out _) &&
            lower!.Code==clock.Code,
            "comparação de códigos não depende da capitalização");

        Check(!TtsGradeCommandGate.TryAuthorize(catalogue,
            "C:\\fake.mp3",out _,out _) &&
            !TtsGradeCommandGate.TryAuthorize(catalogue,
                "@TTS_NAO_EXISTE",out _,out _),
            "caminho de arquivo e código inventado não se tornam comandos TTS");

        catalogue.Recipes[index]=clock with
        {
            Enabled=true,
            Trigger=TtsRecipeTrigger.Manual
        };
        Check(!TtsGradeCommandGate.TryAuthorize(catalogue,clock.Code,
            out _,out _),
            "receita manual não é confundida com atalho automático da grade");

        catalogue.Recipes[index]=clock with {Enabled=true};
        var unexpected=catalogue.Recipes[0];
        catalogue.Recipes.Add(unexpected with
        {
            Id="id-extra",
            Code=clock.Code
        });
        Check(!TtsGradeCommandGate.TryAuthorize(catalogue,clock.Code,
            out _,out _),
            "catálogo com código duplicado é rejeitado sem inserção na grade");
        Console.WriteLine("TTS_GRADE_COMMAND_GATE_ACCEPTANCE_OK");
    }
}
