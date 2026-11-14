using System;
using System.IO;
using System.Linq;
using Catarina.TtsCenter;

internal static class TtsNativeDropAcceptance
{
    public static void Run()
    {
        static void Check(bool condition,string message)
        {
            if(!condition)
                throw new InvalidOperationException(
                    "TTS_NATIVE_DROP_ACCEPTANCE_FAILED: "+message);
            Console.WriteLine("OK "+message);
        }
        var catalog=TtsProductionCatalogue.CreateTopTenStarter();
        var recipe=catalog.Recipes.Single(r=>r.Code=="@TTS_AC_HORA")
            with
            {
                Enabled=true,
                Content=TtsRecipeContent.FixedScript,
                FixedText="Catarina FM, a rádio da nossa terra.",
                Output=TtsRecipeOutput.VoiceOnly,
                Trigger=TtsRecipeTrigger.PlaylistCode
            };
        var index=catalog.Recipes.FindIndex(r=>r.Id==recipe.Id);
        catalog.Recipes[index]=recipe;
        var native=TtsNativeRecipePublisher.ForEnabledFixedRecipe(
            catalog,recipe.Id);
        Check(native.Code==recipe.Code &&
              native.Text==recipe.FixedText &&
              native.Provider=="Google",
            "salvar rotina de texto fixo publica o mesmo código para o motor nativo");
        var offer=new TtsGradeCommandOffer(recipe.Code,recipe.Id,
            recipe.ProgramId,recipe.PresetId,recipe.Output,false);
        var allowed=TtsNativeDropPolicy.Decide(
            recipe,offer,true,false,true,true,null);
        Check(allowed.Kind==TtsNativeDropResultKind.InsertFutureCode,
            "texto fixo validado pode ser gravado no bloco futuro");
        Check(!TtsNativeDropPolicy.Decide(
            recipe,offer,true,false,false,false,null).Allowed,
            "código sem cadastro no motor nativo não vai para a grade");
        Check(!TtsNativeDropPolicy.Decide(
            recipe,offer,false,true,true,true,null).Allowed,
            "fila próxima ao AR não recebe marcador sem mídia");

        var live=recipe with {Content=TtsRecipeContent.CurrentClock};
        catalog.Recipes[index]=live;
        bool refused=false;
        try{TtsNativeRecipePublisher.ForEnabledFixedRecipe(catalog,recipe.Id);}
        catch(InvalidOperationException){refused=true;}
        Check(refused,"hora certa nunca pode ser publicada como fala estática");
        catalog.Recipes[index]=recipe;
        Check(!TtsNativeDropPolicy.Decide(
            live,offer,true,false,true,true,null).Allowed,
            "hora certa exige mecanismo dinâmico validado no instante real");
        var search=recipe with {Content=TtsRecipeContent.OpenAiCurrentResearch};
        Check(!TtsNativeDropPolicy.Decide(
            search,offer,true,false,true,true,null).Allowed,
            "pesquisa OpenAI não é enganada por alimentador antigo de texto fixo");
        var textOnly=recipe with {Output=TtsRecipeOutput.ScriptOnly};
        Check(!TtsNativeDropPolicy.Decide(
            textOnly,offer,true,false,true,true,null).Allowed,
            "texto para locutor não é apresentado como áudio pronto");

        var files=new[]{"um.mp3","dois.mp3","tres.mp3"};
        var codes=new[]{"C001","V001","M020"};
        var inserted=TtsNativeDropPolicy.FutureInsertion(
            codes,files,1,recipe.Code);
        Check(inserted.Codes.SequenceEqual(
            ["C001",recipe.Code,"V001","M020"]) &&
              inserted.Pins.SequenceEqual(
                  ["um.mp3","","dois.mp3","tres.mp3"]),
            "inserção preserva a ordem e os caminhos de todas as músicas");
        var twice=TtsNativeDropPolicy.FutureInsertion(
            inserted.Codes,inserted.Pins,3,recipe.Code);
        Check(twice.Codes.Count(c=>c==recipe.Code)==2 &&
              twice.Pins.Length==twice.Codes.Length &&
              twice.Pins[3]=="" &&
              twice.Pins[^1]=="tres.mp3",
            "duas ocorrências do mesmo código permanecem independentes");
        bool throws=false;
        try
        {
            TtsNativeDropPolicy.FutureInsertion(
                codes,["um.mp3"],1,recipe.Code);
        }
        catch(InvalidDataException){throws=true;}
        Check(throws,"bloco com caminhos desalinhados é recusado");

        var folder=Path.Combine(Path.GetTempPath(),
            "catarina-tts-native-drop-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        try
        {
            var path=Path.Combine(folder,"fala.wav");
            File.WriteAllBytes(path,new byte[512]);
            var queue=TtsNativeDropPolicy.Decide(recipe,offer,
                false,true,true,true,path);
            Check(queue.Kind==TtsNativeDropResultKind.InsertReadyAudio &&
                  queue.AudioPath==path,
                "arquivo existente e permitido é elegível à fila já carregada");
            File.Delete(path);
            Check(!TtsNativeDropPolicy.Decide(
                recipe,offer,false,true,true,true,path).Allowed,
                "arquivo removido após produção nunca é aceito na fila");
        }
        finally{Directory.Delete(folder,true);}
        Console.WriteLine("TTS_NATIVE_DROP_ACCEPTANCE_OK");
    }
}
