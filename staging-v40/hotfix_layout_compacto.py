# LAYOUT COMPACTO / RESPONSIVO
# - remove a linha extra do caminho da Biblioteca
# - navegação ↑/⌂ vai para a barra superior
# - lista do Acervo fica quase uma linha por áudio
# - topo inteiro escala junto quando a altura diminui
# - cards Última / No Ar / Próxima usam mais largura sem estourar telas menores

def must_layout(text, old, new, label):
    if old not in text:
        raise SystemExit(label + " não encontrado")
    return text.replace(old, new, 1)

xaml_file = root / "MainWindow.xaml"
x = xaml_file.read_text(encoding="utf-8")

x = must_layout(x,
'<Border Grid.Row="0" Background="#14273B" CornerRadius="10" Padding="10" Margin="0,0,0,6">',
'<Border Grid.Row="0" Background="#14273B" CornerRadius="10" Padding="6" Margin="0,0,0,6" ClipToBounds="True">',
"cabeçalho")

x = must_layout(x,
'''          <StackPanel Grid.Column="0" VerticalAlignment="Center" HorizontalAlignment="Center" Margin="3">
            <Border Width="118" Height="70" Background="#102235" CornerRadius="8" Padding="5">
              <Grid>
                <TextBlock x:Name="LegacyLogoPlaceholder" Text="LOGO" Foreground="#557185"
                           FontSize="12" FontWeight="Bold" HorizontalAlignment="Center" VerticalAlignment="Center" />
                <Image x:Name="LegacyLogoImage" Stretch="Uniform" />
              </Grid>
            </Border>
            <TextBlock Text="Catarina Automação FM" Foreground="#8FE4D0" FontSize="10"
                       FontWeight="SemiBold" Margin="0,5,0,0" HorizontalAlignment="Center" />
          </StackPanel>''',
'''          <Viewbox Grid.Column="0" Stretch="Uniform" StretchDirection="Both" Margin="3">
            <StackPanel Width="140" Height="102" VerticalAlignment="Center" HorizontalAlignment="Center">
              <Border Width="118" Height="70" Background="#102235" CornerRadius="8" Padding="5" HorizontalAlignment="Center">
                <Grid>
                  <TextBlock x:Name="LegacyLogoPlaceholder" Text="LOGO" Foreground="#557185"
                             FontSize="12" FontWeight="Bold" HorizontalAlignment="Center" VerticalAlignment="Center" />
                  <Image x:Name="LegacyLogoImage" Stretch="Uniform" />
                </Grid>
              </Border>
              <TextBlock Text="Catarina Automação FM" Foreground="#8FE4D0" FontSize="10"
                         FontWeight="SemiBold" Margin="0,5,0,0" HorizontalAlignment="Center" />
            </StackPanel>
          </Viewbox>''',
"logo responsiva")

x = must_layout(x,
'''            <StackPanel VerticalAlignment="Center">
              <DockPanel Margin="1,0,1,4">''',
'''            <Viewbox Stretch="Uniform" StretchDirection="Both">
            <StackPanel VerticalAlignment="Center" Width="145" Height="82">
              <DockPanel Margin="1,0,1,4">''',
"VU início")
x = must_layout(x,
'''              </ProgressBar>
            </StackPanel>
          </Border>

          <!-- Cards superiores agora são contadores reais, todos em segundos/tempo. -->''',
'''              </ProgressBar>
            </StackPanel>
            </Viewbox>
          </Border>

          <!-- Cards superiores agora são contadores reais, todos em segundos/tempo. -->''',
"VU fim")

x = must_layout(x,
'''          <Border Grid.Column="3" Background="#152A3A" BorderBrush="#31566A" BorderThickness="1" CornerRadius="8" Padding="10" Margin="2">
            <StackPanel VerticalAlignment="Center">
              <TextBlock x:Name="LegacyWeatherLocationText" Foreground="#8EC7E5" FontSize="9" FontWeight="Bold">SÃO JOÃO DO SUL · SC</TextBlock>
              <TextBlock x:Name="LegacyWeatherText" FontSize="20" FontWeight="Bold" Margin="0,6,0,0">--°C</TextBlock>
              <TextBlock x:Name="LegacyWeatherDetailText" Foreground="#94AFBF" FontSize="9" TextWrapping="Wrap">Buscando clima atual...</TextBlock>
            </StackPanel>
          </Border>''',
'''          <Border Grid.Column="3" Background="#152A3A" BorderBrush="#31566A" BorderThickness="1" CornerRadius="8" Padding="6" Margin="2">
            <Viewbox Stretch="Uniform" StretchDirection="Both">
              <StackPanel VerticalAlignment="Center" Width="165" Height="82">
                <TextBlock x:Name="LegacyWeatherLocationText" Foreground="#8EC7E5" FontSize="9" FontWeight="Bold">SÃO JOÃO DO SUL · SC</TextBlock>
                <TextBlock x:Name="LegacyWeatherText" FontSize="20" FontWeight="Bold" Margin="0,6,0,0">--°C</TextBlock>
                <TextBlock x:Name="LegacyWeatherDetailText" Foreground="#94AFBF" FontSize="9" TextWrapping="Wrap">Buscando clima atual...</TextBlock>
              </StackPanel>
            </Viewbox>
          </Border>''',
"clima responsivo")

x = must_layout(x,
'''          <StackPanel Grid.Column="4" VerticalAlignment="Center" HorizontalAlignment="Right" Margin="4">
            <TextBlock x:Name="LegacyClockText" FontSize="40" FontWeight="Bold" HorizontalAlignment="Right">00:00:00</TextBlock>
            <TextBlock x:Name="LegacyDateText" Foreground="#A5BDD0" FontSize="13" HorizontalAlignment="Right">Data local</TextBlock>
            <Button Content="⚙" FontSize="19" Width="42" Height="36" Padding="4" Margin="0,7,0,0"
                    HorizontalAlignment="Right" Click="LegacyToggleAdvancedButton_Click"
                    ToolTip="Ferramentas e Ajustes do Catarina Automação FM" />
          </StackPanel>''',
'''          <Viewbox Grid.Column="4" Stretch="Uniform" StretchDirection="Both" HorizontalAlignment="Stretch" VerticalAlignment="Stretch" Margin="4">
            <StackPanel Width="165" Height="100" VerticalAlignment="Center" HorizontalAlignment="Right">
              <TextBlock x:Name="LegacyClockText" FontSize="40" FontWeight="Bold" HorizontalAlignment="Right">00:00:00</TextBlock>
              <TextBlock x:Name="LegacyDateText" Foreground="#A5BDD0" FontSize="13" HorizontalAlignment="Right">Data local</TextBlock>
              <Button Content="⚙" FontSize="19" Width="42" Height="30" Padding="3" Margin="0,4,0,0"
                      HorizontalAlignment="Right" Click="LegacyToggleAdvancedButton_Click"
                      ToolTip="Ferramentas e Ajustes do Catarina Automação FM" />
            </StackPanel>
          </Viewbox>''',
"relógio responsivo")

x = must_layout(x,
'<Grid x:Name="LegacyDeckStrip" Grid.Row="0" Width="720" HorizontalAlignment="Center">',
'<Grid x:Name="LegacyDeckStrip" Grid.Row="0" HorizontalAlignment="Stretch" MaxWidth="1200" Margin="12,0">',
"faixa dos 3 cards")

x = must_layout(x,
'''            <Grid.RowDefinitions><RowDefinition Height="Auto" /><RowDefinition Height="Auto" />
              <RowDefinition Height="*" /><RowDefinition Height="Auto" />
              <RowDefinition Height="Auto" /></Grid.RowDefinitions>''',
'''            <Grid.RowDefinitions><RowDefinition Height="Auto" /><RowDefinition Height="0" />
              <RowDefinition Height="*" /><RowDefinition Height="0" />
              <RowDefinition Height="Auto" /></Grid.RowDefinitions>''',
"linhas da biblioteca")

x = must_layout(x,
'''              <StackPanel DockPanel.Dock="Right" Orientation="Horizontal">
                <Button Content="⌂" Width="34" Height="32" Padding="2" FontSize="15" Click="BrowseLibraryButton_Click" ToolTip="Escolher pasta" />''',
'''              <StackPanel DockPanel.Dock="Right" Orientation="Horizontal">
                <Button Content="↑" Width="30" Height="30" Padding="1" FontSize="14" Click="LegacyFolderUpButton_Click" ToolTip="Voltar uma pasta" />
                <Button Content="⌂" Width="30" Height="30" Padding="1" FontSize="14" Click="LegacyFolderHomeButton_Click" ToolTip="Início do acervo" />
                <Button Content="▣" Width="30" Height="30" Padding="1" FontSize="13" Click="BrowseLibraryButton_Click" ToolTip="Escolher pasta" />''',
"navegação compacta")

x = must_layout(x,
'<DockPanel Grid.Row="1" Background="#19334B" Margin="7,1,7,5">',
'<DockPanel Grid.Row="1" Background="#19334B" Margin="0" Height="0" Visibility="Collapsed">',
"linha do caminho")

x = must_layout(x,
'''            <TextBlock Grid.Row="4" Foreground="#9CB7CA" Margin="12,6"
                       FontSize="11">Selecione e ➜ adicione · duplo clique também adiciona · ou arraste para qualquer ponto da playlist</TextBlock>''',
'''            <TextBlock Grid.Row="4" Foreground="#7897AA" Margin="8,2"
                       FontSize="9">Duplo clique adiciona · arraste para a playlist</TextBlock>''',
"rodapé da biblioteca")

x = must_layout(x,
'''              <DataGrid x:Name="LibraryGrid" AlternationCount="2"
                        HeadersVisibility="None" RowHeaderWidth="0"
                        SelectionMode="Extended" SelectionUnit="FullRow"
                        HorizontalScrollBarVisibility="Disabled"''',
'''              <DataGrid x:Name="LibraryGrid" AlternationCount="2"
                        HeadersVisibility="None" RowHeaderWidth="0" RowHeight="23"
                        MinRowHeight="22" FontSize="11" GridLinesVisibility="Horizontal"
                        SelectionMode="Extended" SelectionUnit="FullRow"
                        HorizontalScrollBarVisibility="Disabled"''',
"grade compacta do acervo")

x = must_layout(x,
'''                        <DockPanel Margin="5,3">
                          <TextBlock DockPanel.Dock="Left" Text="♫" FontSize="21"
                                     Foreground="#AA87DC" Margin="0,0,8,0" />
                          <TextBlock DockPanel.Dock="Right" Text="{Binding DurationLabel}" FontFamily="Consolas" FontSize="10"
                                     Foreground="#9DC9D9" Margin="8,0,2,0" VerticalAlignment="Center" />
                          <TextBlock DockPanel.Dock="Right" Text="{Binding Code, StringFormat=[{0}]}" FontSize="10"
                                     Foreground="#90E6CB" FontWeight="Bold" Margin="4,0,4,0"
                                     VerticalAlignment="Center" />
                          <TextBlock Text="{Binding Title}" FontSize="12"
                                     TextTrimming="CharacterEllipsis" VerticalAlignment="Center" />
                        </DockPanel>''',
'''                        <DockPanel Margin="3,0" LastChildFill="True">
                          <TextBlock DockPanel.Dock="Left" Text="♫" FontSize="13"
                                     Foreground="#AA87DC" Margin="0,0,5,0" VerticalAlignment="Center" />
                          <TextBlock DockPanel.Dock="Right" Text="{Binding DurationLabel}" FontFamily="Consolas" FontSize="9"
                                     Foreground="#86A8B7" Margin="5,0,2,0" VerticalAlignment="Center" />
                          <TextBlock DockPanel.Dock="Right" Text="{Binding Code, StringFormat=[{0}]}" FontSize="9"
                                     Foreground="#78CDBA" FontWeight="SemiBold" Margin="3,0,3,0"
                                     VerticalAlignment="Center" />
                          <TextBlock Text="{Binding Title}" FontSize="11"
                                     TextTrimming="CharacterEllipsis" VerticalAlignment="Center" />
                        </DockPanel>''',
"linha compacta do acervo")

xaml_file.write_text(x, encoding="utf-8")

settings_file = root / "MainWindow.Settings.cs"
s = settings_file.read_text(encoding="utf-8")
s = s.replace("private double _deckStripWidth = 720;",
              "private double _deckStripWidth = 1200;", 1)
s = must_layout(s,
'''        if (LegacyDeckStrip is not null)
            LegacyDeckStrip.Width = Math.Clamp(_deckStripWidth, 480, 1100);''',
'''        if (LegacyDeckStrip is not null)
        {
            LegacyDeckStrip.Width = double.NaN;
            LegacyDeckStrip.MaxWidth = Math.Clamp(_deckStripWidth, 800, 1500);
        }''',
"largura responsiva dos cards")
s = s.replace(
'CreateSettingsSlider("Largura dos 3 cards (Última / No Ar / Próxima)", 480, 1100, _deckStripWidth',
'CreateSettingsSlider("Largura máxima dos 3 cards (Última / No Ar / Próxima)", 800, 1500, _deckStripWidth', 1)
settings_file.write_text(s, encoding="utf-8")

quick_file = root / "MainWindow.QuickPads.cs"
q = quick_file.read_text(encoding="utf-8")
q = must_layout(q,
'_deckStripWidth = Math.Clamp(settings.DeckStripWidth, 480, 1100);',
'''_deckStripWidth = settings.DeckStripWidth <= 720
            ? 1200
            : Math.Clamp(settings.DeckStripWidth, 800, 1500);''',
"migração da largura dos cards")
quick_file.write_text(q, encoding="utf-8")

store_file = root / "Services" / "NativeMixerSettingsStore.cs"
n = store_file.read_text(encoding="utf-8")
n = n.replace("public double DeckStripWidth { get; init; } = 720;",
              "public double DeckStripWidth { get; init; } = 1200;", 1)
store_file.write_text(n, encoding="utf-8")
