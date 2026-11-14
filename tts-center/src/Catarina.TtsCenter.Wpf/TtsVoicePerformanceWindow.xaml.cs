using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Windows;
using System.Windows.Controls;
using Catarina.TtsCenter;

namespace Catarina.TtsCenter.Wpf;

public partial class TtsVoicePerformanceWindow : Window
{
    private sealed record ProgramOption(string Id,string Name);
    private readonly TtsProductionCatalogue _catalogue;
    private readonly TtsVoicePerformanceStore _store=new();
    private string? _selectedId;
    private bool _loading;

    public TtsVoicePerformanceWindow(TtsProductionCatalogue catalogue)
    {
        InitializeComponent();
        _catalogue=catalogue??throw new ArgumentNullException(nameof(catalogue));
        VoicePicker.ItemsSource=catalogue.Voices
            .OrderBy(x=>x.StageName).ToArray();
        ProgramPicker.ItemsSource=
            new[]{new ProgramOption("","Todos os programas")}
                .Concat(catalogue.Programs
                    .OrderBy(x=>x.Name)
                    .Select(x=>new ProgramOption(x.Id,x.Name))).ToArray();
        VoicePicker.SelectedIndex=0;
        ProgramPicker.SelectedIndex=0;
        Reload();
        ResetFields();
    }

    private void Reload(string? selected=null)
    {
        var items=_store.Read()
            .OrderBy(x=>x.VoiceId,StringComparer.OrdinalIgnoreCase)
            .ThenBy(x=>x.Name,StringComparer.CurrentCultureIgnoreCase)
            .ToArray();
        _loading=true;
        try
        {
            ProfilesList.ItemsSource=items;
            ProfilesList.SelectedItem=items.FirstOrDefault(x=>x.Id==selected);
        }
        finally{_loading=false;}
    }

    private void ResetFields()
    {
        _loading=true;
        try
        {
            _selectedId=null;
            ProfilesList.SelectedItem=null;
            NameBox.Text="";
            DirectionBox.Text="";
            TrackBox.Text="";
            ProgramPicker.SelectedIndex=0;
        }
        finally{_loading=false;}
    }

    private void ProfilesList_SelectionChanged(
        object sender,SelectionChangedEventArgs e)
    {
        if(_loading || ProfilesList.SelectedItem is not TtsVoicePerformanceProfile profile)
            return;
        _selectedId=profile.Id;
        VoicePicker.SelectedItem=_catalogue.Voices.FirstOrDefault(x=>x.Id==profile.VoiceId);
        ProgramPicker.SelectedItem=((IEnumerable<ProgramOption>)ProgramPicker.ItemsSource)
            .FirstOrDefault(x=>x.Id==(profile.ProgramId??"")) ??
            ((IEnumerable<ProgramOption>)ProgramPicker.ItemsSource).First();
        NameBox.Text=profile.Name;
        DirectionBox.Text=profile.Direction;
        TrackBox.Text=profile.BackgroundTrackPath??"";
    }

    private void New_Click(object sender,RoutedEventArgs e)
    {
        ResetFields();
        Status.Text="Novo estilo. Escolha a voz, o programa e descreva como deve falar.";
    }

    private void Save_Click(object sender,RoutedEventArgs e)
    {
        if(VoicePicker.SelectedItem is not TtsVoiceProfile voice)
        {
            Status.Text="Escolha um locutor cadastrado.";
            return;
        }
        var name=NameBox.Text.Trim();
        var direction=DirectionBox.Text.Trim();
        if(name.Length<2 || name.Length>140 ||
           direction.Length<15 || direction.Length>5000)
        {
            Status.Text="Informe nome e direção de voz (mínimo 15 caracteres).";
            return;
        }
        var program=(ProgramPicker.SelectedItem as ProgramOption)?.Id ?? "";
        var style=new TtsVoicePerformanceProfile(
            _selectedId??Guid.NewGuid().ToString("N"),voice.Id,
            name,direction,string.IsNullOrWhiteSpace(program)?null:program,
            string.IsNullOrWhiteSpace(TrackBox.Text)
                ? null : TrackBox.Text.Trim());
        try
        {
            var all=_store.Read().ToList();
            var i=all.FindIndex(x=>x.Id==style.Id);
            if(i<0)all.Add(style);
            else all[i]=style;
            _store.Save(all);
            _selectedId=style.Id;
            Reload(style.Id);
            Status.Text="Estilo salvo para "+voice.StageName+
                ". Pode ser escolhido na produção de falas.";
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            UnauthorizedAccessException)
        {
            Status.Text="Não foi possível salvar: "+ex.Message;
        }
    }

    private void Delete_Click(object sender,RoutedEventArgs e)
    {
        if(_selectedId is null)
        {
            Status.Text="Selecione um estilo para excluir.";
            return;
        }
        if(MessageBox.Show(this,"Excluir só este estilo? A voz e os áudios "+
            "já gerados serão mantidos.","Excluir estilo",
            MessageBoxButton.YesNo,MessageBoxImage.Question)!=MessageBoxResult.Yes)
            return;
        try
        {
            var all=_store.Read().Where(x=>x.Id!=_selectedId).ToArray();
            _store.Save(all);
            Reload();
            ResetFields();
            Status.Text="Estilo excluído. A voz continua cadastrada.";
        }
        catch(Exception ex) when(ex is IOException or InvalidDataException or
            UnauthorizedAccessException)
        {
            Status.Text="Não foi possível excluir: "+ex.Message;
        }
    }
}
