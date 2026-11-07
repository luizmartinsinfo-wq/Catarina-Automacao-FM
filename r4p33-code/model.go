package main

import (
	"bufio"
	"crypto/rand"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io/fs"
	"log"
	"math"
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"sync"
	"time"
)

// Keep the approved playlist baseline; R4P28 prepares button PCM in the background.
const version = "1.13.20-LAB-2M-R4P47"

type Track struct {
	ID       string  `json:"id"`
	Path     string  `json:"path"`
	Title    string  `json:"title"`
	Artist   string  `json:"artist"`
	Kind     string  `json:"kind"`
	Duration float64 `json:"duration"`
	AddedAt  string  `json:"addedAt"`
	Code     string  `json:"code"`
	// Previous generated commercial codes remain valid in old MAPA files,
	// although the on-screen code now follows the audio filename.
	LegacyCode  string          `json:"legacyCode,omitempty"`
	BedID       string          `json:"bedId,omitempty"`
	Speech      *SpeechMetadata `json:"speech,omitempty"`
	Edit        *AudioEdit      `json:"edit,omitempty"`
	Chorus      *AudioChorus    `json:"chorus,omitempty"`
	IsChorus    bool            `json:"isChorus,omitempty"`
	Stamp       *AudioStamp     `json:"stamp,omitempty"`
	ReadingText string          `json:"readingText,omitempty"`
}
type Entry struct {
	Speech          *PreparedSpeech `json:"speech,omitempty"`
	SelectedTrackID string          `json:"selectedTrackId,omitempty"`
	PlanRevision    string          `json:"planRevision,omitempty"`
	PlanLength      int             `json:"planLength,omitempty"`
	PlanIndex       int             `json:"planIndex,omitempty"`
	BlockKind       string          `json:"blockKind,omitempty"`
	ID              string          `json:"id"`
	TrackID         string          `json:"trackId"`
	PoolRef         string          `json:"poolRef,omitempty"`
	Source          string          `json:"source"`
	BlockID         string          `json:"blockId,omitempty"`
	BlockName       string          `json:"blockName,omitempty"`
	ProgramName     string          `json:"programName,omitempty"`
	ScheduledAt     string          `json:"scheduledAt,omitempty"`
}

// Keeps the visible location of a disabled TXT block without leaving silent
// or invalid media entries in the official broadcast queue.
type DisabledBlockAnchor struct {
	BeforeID string `json:"beforeId,omitempty"`
	AfterID  string `json:"afterId,omitempty"`
	Position int    `json:"position"`
	// Keep the exact unplayed entries so restoring a partially aired block
	// never restarts its TXT from the first jingle or commercial.
	Pending []Entry `json:"pending,omitempty"`
}
type Schedule struct {
	ID          string   `json:"id"`
	Name        string   `json:"name"`
	At          string   `json:"at"`
	Days        []int    `json:"days"`
	From        string   `json:"from"`
	Until       string   `json:"until"`
	TrackIDs    []string `json:"trackIds"`
	Enabled     bool     `json:"enabled"`
	HardStart   bool     `json:"hardStart,omitempty"`
	BlockKind   string   `json:"blockKind,omitempty"`
	ProgramName string   `json:"programName,omitempty"` // optional # PROGRAMA: name on a TXT line
}

// ProgramSlot labels a weekly show; it does not insert audio or change playout.
type ProgramSlot struct {
	ID      string `json:"id"`
	Name    string `json:"name"`
	At      string `json:"at"`
	Days    []int  `json:"days"`
	Enabled bool   `json:"enabled"`
}
type Settings struct {
	Shortcuts              KeyboardShortcuts       `json:"shortcuts"`
	Crossfade              float64                 `json:"crossfade"`
	FadeIn                 float64                 `json:"fadeIn"`
	FadeOut                float64                 `json:"fadeOut"`
	Transitions            AudioTransitionProfiles `json:"transitions"`
	StampAutomation        StampAutomation         `json:"stampAutomation"`
	ChorusSeconds          float64                 `json:"chorusSeconds"`
	Master                 float64                 `json:"master"`
	GradeVolume            float64                 `json:"gradeVolume"` // volume independent of physical output master
	Duck                   float64                 `json:"duck"`
	Bed                    float64                 `json:"bed"`
	VoiceVolume            float64                 `json:"voiceVolume"` // independent voice/TTS bus, defaults to 100%
	AutoFill               bool                    `json:"autoFill"`
	RepeatMinutes          int                     `json:"repeatMinutes"`
	OfficialDevice         string                  `json:"officialDevice"`
	OfficialEngine         string                  `json:"officialEngine,omitempty"` // "wasapi" (padrão Windows) ou "web" (recuperação)
	WASAPIOfficialDevice   string                  `json:"wasapiOfficialDevice,omitempty"`
	WASAPIButtonsDevice    string                  `json:"wasapiButtonsDevice,omitempty"`
	WASAPICueDevice        string                  `json:"wasapiCueDevice,omitempty"`
	WASAPIAuxDevice        string                  `json:"wasapiAuxDevice,omitempty"`
	ButtonsEngine          string                  `json:"buttonsEngine,omitempty"`
	CueEngine              string                  `json:"cueEngine,omitempty"`
	AuxEngine              string                  `json:"auxEngine,omitempty"`
	ButtonsDevice          string                  `json:"buttonsDevice"`
	CueDevice              string                  `json:"cueDevice"`
	AuxDevice              string                  `json:"auxDevice"`
	ButtonsVolume          float64                 `json:"buttonsVolume"`
	CueVolume              float64                 `json:"cueVolume"`
	AuxVolume              float64                 `json:"auxVolume"`
	OutputLabels           map[string]string       `json:"outputLabels,omitempty"` // operator labels, not physical endpoint identifiers
	AutoInterleave         bool                    `json:"autoInterleave"`
	AllowCommercialInMusic bool                    `json:"allowCommercialInMusic"`
	AllowMusicInCommercial bool                    `json:"allowMusicInCommercial"`
	AllowRemoveJingles     bool                    `json:"allowRemoveJingles"`
	AllowRemoveMusicBlocks bool                    `json:"allowRemoveMusicBlocks"`
	AllowRemoveAdBlocks    bool                    `json:"allowRemoveAdBlocks"`
	MusicJingles           bool                    `json:"musicJingles"`
	VoiceBedEnabled        bool                    `json:"voiceBedEnabled"`
	VoiceBedVolume         *float64                `json:"voiceBedVolume,omitempty"` // nil = 10% on existing installations
	VoiceBedID             string                  `json:"voiceBedId"`
	VoiceBedNews           bool                    `json:"voiceBedNews"`
	TextPlanEnabled        bool                    `json:"textPlanEnabled"`
	TextPlanPath           string                  `json:"textPlanPath"`
	MapPlanEnabled         bool                    `json:"mapPlanEnabled"`
	MapPlanPath            string                  `json:"mapPlanPath"`
	GradeBlockMinutes      int                     `json:"gradeBlockMinutes"`
	MapBlockMinutes        int                     `json:"mapBlockMinutes"`
	BlockOverrunSeconds    int                     `json:"blockOverrunSeconds"`
	ProgramGuide           []ProgramSlot           `json:"programGuide,omitempty"`
	PlanHours              int                     `json:"planHours"`
	ClockVoice             string                  `json:"clockVoice"`
	ClockSource            string                  `json:"clockSource"`
	ClockPresetID          string                  `json:"clockPresetId"`
	ClockFolder            string                  `json:"clockFolder"`
	MediaRoot              string                  `json:"mediaRoot,omitempty"`
	RDSCommercialEnabled   bool                    `json:"rdsCommercialEnabled"`
	RDSCommercialText      string                  `json:"rdsCommercialText"`
}

// Keys are independent of cart shortcuts and live in the same saved settings.
type KeyboardShortcuts struct {
	Play   string `json:"play"`
	Pause  string `json:"pause"`
	Next   string `json:"next"`
	Stop   string `json:"stop"`
	Center string `json:"center"`
}

func defaultKeyboardShortcuts() KeyboardShortcuts {
	return KeyboardShortcuts{Play: "P", Pause: "Ctrl+SPACE", Next: "N", Stop: "Ctrl+Shift+X", Center: "T"}
}

func validateKeyboardShortcuts(keys KeyboardShortcuts) error {
	seen := map[string]string{}
	for name, key := range map[string]string{"Play": keys.Play, "Pausa": keys.Pause, "Próximo": keys.Next, "Parar tudo": keys.Stop, "Centralizar": keys.Center} {
		canonical, err := normalizedCartShortcut(key)
		if err != nil || canonical != key {
			return fmt.Errorf("atalho inválido em %s", name)
		}
		if key != "" {
			if previous := seen[key]; previous != "" {
				return fmt.Errorf("atalho %s repetido entre %s e %s", key, previous, name)
			}
			seen[key] = name
		}
	}
	return nil
}

func shortcutCartCollision(keys KeyboardShortcuts, carts []CartOption) error {
	for _, key := range []string{keys.Play, keys.Pause, keys.Next, keys.Stop, keys.Center} {
		if key == "" {
			continue
		}
		for i, cart := range carts {
			if key == cart.Shortcut {
				return fmt.Errorf("o atalho %s já está no disparo rápido %d", key, i+1)
			}
		}
	}
	return nil
}

// An audio category has its own crossfade, attack and release. Track-level
// edits continue to override the fade-in and fade-out of its category.
type AudioTransition struct {
	Crossfade float64 `json:"crossfade"`
	FadeIn    float64 `json:"fadeIn"`
	FadeOut   float64 `json:"fadeOut"`
}

type AudioTransitionProfiles struct {
	Music      AudioTransition `json:"music"`
	Jingle     AudioTransition `json:"jingle"`
	Commercial AudioTransition `json:"commercial"`
	Voice      AudioTransition `json:"voice"`
	TTS        AudioTransition `json:"tts"`
	News       AudioTransition `json:"news"`
	Bed        AudioTransition `json:"bed"`
}

func defaultAudioTransitions() AudioTransitionProfiles {
	return AudioTransitionProfiles{
		Music: AudioTransition{Crossfade: 1.5, FadeIn: 0.1, FadeOut: 1.0},
		// Vinhetas entram secas por padrão, sem perder o primeiro ataque.
		Jingle:     AudioTransition{Crossfade: 0, FadeIn: 0, FadeOut: 0},
		Commercial: AudioTransition{Crossfade: 0, FadeIn: 0.05, FadeOut: 0.1},
		Voice:      AudioTransition{Crossfade: 0, FadeIn: 0.05, FadeOut: 0.2},
		TTS:        AudioTransition{Crossfade: 0, FadeIn: 0.05, FadeOut: 0.15},
		News:       AudioTransition{Crossfade: 0, FadeIn: 0.05, FadeOut: 0.2},
		Bed:        AudioTransition{Crossfade: 0, FadeIn: 0.2, FadeOut: 0.5},
	}
}

type FolderRoot struct {
	Path         string `json:"path"`
	Name         string `json:"name"`
	Kind         string `json:"kind"`
	Group        string `json:"group,omitempty"` // optional operator shortcut section; empty follows audio kind
	ShowInStudio *bool  `json:"showInStudio,omitempty"`
}

// An operator's manual reorder pins only the concrete choices for that
// scheduled date. The TXT keeps its MUSICA/VHT/folder references, so the
// weekly template still draws normally on other days.
type PlanChoicePin struct {
	References []string `json:"references"`
	Selected   []string `json:"selected"`
}
type State struct {
	ManualCodesOnly        bool                           `json:"manualCodesOnly,omitempty"`
	AudioCodeSerial        map[string]int                 `json:"audioCodeSerial,omitempty"` // Last number issued per audio type. Never recycle deleted/edited codes.
	MediaFoldersPrepared   bool                           `json:"mediaFoldersPrepared,omitempty"`
	MediaFolderLayout      int                            `json:"mediaFolderLayout,omitempty"`
	Readings               []LiveReading                  `json:"readings"`
	StudioLayout           StudioLayout                   `json:"studioLayout"`
	SmartScripts           []SmartScript                  `json:"smartScripts"`
	ProgramProfiles       []SmartProgramProfile           `json:"programProfiles,omitempty"`
	SmartAuto              SmartAuto                      `json:"smartAuto"`
	SpeechCommands         []SpeechCommand                `json:"speechCommands"`
	SpeechAutomation       SpeechAutomation               `json:"speechAutomation"`
	AudioFolders           []AudioFolder                  `json:"audioFolders"`
	Campaigns              []CommercialCampaign           `json:"campaigns"`
	CommercialGroups       []CommercialGroup              `json:"commercialGroups,omitempty"`
	Version                int                            `json:"version"`
	Tracks                 []Track                        `json:"tracks"`
	Queue                  []Entry                        `json:"queue"`
	Carts                  []string                       `json:"carts"`
	CartOptions            []CartOption                   `json:"cartOptions"`
	Carts2                 []string                       `json:"carts2"`
	CartOptions2           []CartOption                   `json:"cartOptions2"`
	CartTabNames           []string                       `json:"cartTabNames"`
	Schedules              []Schedule                     `json:"schedules"`
	Settings               Settings                       `json:"settings"`
	JingleDefaultsMigrated bool                           `json:"jingleDefaultsMigrated,omitempty"`
	Runs                   map[string]bool                `json:"runs"`
	PlanOverrides          map[string]string              `json:"planOverrides,omitempty"`  // one-day "disabled" or "removed"; TXT stays intact
	PlanChoicePins         map[string]PlanChoicePin       `json:"planChoicePins,omitempty"` // dated choices after manual future GRADE rearrangement
	DisabledBlockAnchors   map[string]DisabledBlockAnchor `json:"disabledBlockAnchors,omitempty"`
	Roots                  []FolderRoot                   `json:"roots"`
	FolderIcons            map[string]string              `json:"folderIcons,omitempty"`
	Auto                   AutoRotation                   `json:"auto"`
	Played                 []PlaybackRecord               `json:"played"`
	ActivePlaybacks        map[string]PlaybackRecord      `json:"activePlaybacks"`
	PauseHold              bool                           `json:"pauseHold"`
	HoldEntry              *Entry                         `json:"holdEntry,omitempty"`
	TTSPresets             []TTSPreset                    `json:"ttsPresets"`
	ProgramTemplates       []ProgramTemplate              `json:"programTemplates"`
}
type Event struct {
	BlockKind     string  `json:"blockKind,omitempty"`
	Time          string  `json:"time"`
	Action        string  `json:"action"`
	Channel       string  `json:"channel"`
	TrackID       string  `json:"trackId"`
	Title         string  `json:"title"`
	Detail        string  `json:"detail"`
	EntryID       string  `json:"entryId,omitempty"`
	Code          string  `json:"code,omitempty"`
	Artist        string  `json:"artist,omitempty"`
	Kind          string  `json:"kind,omitempty"`
	Source        string  `json:"source,omitempty"`
	BlockID       string  `json:"blockId,omitempty"`
	BlockName     string  `json:"blockName,omitempty"`
	Duration      float64 `json:"duration,omitempty"`
	PlayedSeconds float64 `json:"playedSeconds,omitempty"`
}
type Store struct {
	mu                sync.Mutex
	keyMu             sync.Mutex
	planMu            sync.Mutex
	planWriteMu       sync.Mutex
	clockMu           sync.Mutex
	folderMu          sync.Mutex
	folderScans       map[string]time.Time
	planStatus        TextPlanStatus
	mapStatus         TextPlanStatus
	lastTXTFeed       time.Time
	lastReadingScan   time.Time
	lastAutoMediaScan time.Time
	lastTXTCheck      time.Time
	txtRevisions      map[string]string
	txtCheckCount     int
	// Operator edits are persisted separately, never in cadastro or GRADE/MAPA TXT.
	livePlanEdits     map[string]livePlanEdit
	livePlanReadOnly  bool
	livePlanError     string
	dir               string
	readingRoot       string
	rdsRoot           string
	state             State
	recent            map[string]time.Time
	lease             string
	leaseAt           time.Time
}

func uid() string {
	b := make([]byte, 16)
	if _, e := rand.Read(b); e != nil {
		panic(e)
	}
	return hex.EncodeToString(b)
}
func defaults() State {
	return State{JingleDefaultsMigrated: true, StudioLayout: defaultStudioLayout(), SmartScripts: defaultSmartScripts(), SmartAuto: SmartAuto{Interval: 3, ScriptID: "musical"}, SpeechCommands: defaultSpeechCommands(), SpeechAutomation: SpeechAutomation{Rules: []SpeechVoiceRule{}}, Version: 1, AudioFolders: []AudioFolder{}, Campaigns: []CommercialCampaign{}, Tracks: []Track{}, Queue: []Entry{}, Carts: make([]string, 12), CartOptions: defaultCartOptions(), Carts2: make([]string, 12), CartOptions2: make([]CartOption, 12), CartTabNames: []string{"BOTÕES 1", "BOTÕES 2"}, Schedules: []Schedule{}, Runs: map[string]bool{}, PlanOverrides: map[string]string{}, Roots: []FolderRoot{}, FolderIcons: map[string]string{}, Played: []PlaybackRecord{}, TTSPresets: []TTSPreset{}, ProgramTemplates: []ProgramTemplate{}, ActivePlaybacks: map[string]PlaybackRecord{}, Auto: AutoRotation{NextKind: "music"}, Settings: Settings{Shortcuts: defaultKeyboardShortcuts(), Crossfade: 1.5, FadeIn: 0.1, FadeOut: 1.0, Transitions: defaultAudioTransitions(), StampAutomation: StampAutomation{Mode: "off", At: 15, Gain: 1, Duck: .5}, ChorusSeconds: 20, Master: 0.8, GradeVolume: 1, Duck: 0.28, Bed: 0.18, VoiceVolume: 1, OfficialEngine: "wasapi", ButtonsEngine: "wasapi", CueEngine: "wasapi", AuxEngine: "wasapi", RepeatMinutes: 60, ButtonsVolume: 0.8, CueVolume: 0.7, AuxVolume: 0.8, PlanHours: 24, BlockOverrunSeconds: 60, AutoInterleave: true, AllowCommercialInMusic: true, AllowMusicInCommercial: true, AllowRemoveJingles: true, AllowRemoveMusicBlocks: true, AllowRemoveAdBlocks: true, MusicJingles: true, VoiceBedEnabled: true, RDSCommercialEnabled: true, RDSCommercialText: "Catarina FM 87,9 - A rádio da nossa terra"}}
}
func cleanManualProfile(st *State) {
	// No folders or commands are seeded. Individual audio files receive codes
	// when imported or discovered; commercials keep their filename-based MAPA.
	st.ManualCodesOnly = true
	st.SpeechCommands = []SpeechCommand{}
	st.SmartScripts = []SmartScript{}
}
func openStore(dir string) (*Store, error) {
	rdsRoot, err := openRDSFolder(dir)
	if err != nil {
		return nil, fmt.Errorf("pasta RDS: %w", err)
	}
	// LAB 2M never creates folders beside the EXE or inside a media root.
	// Runtime support files stay privately in the isolated data directory.
	readingRoot := filepath.Join(dir, "Textos")
	if e := os.MkdirAll(readingRoot, 0700); e != nil {
		return nil, e
	}
	for _, previous := range []string{"LEITURA", "LEITURAS"} {
		if e := migrateLegacyReadings(filepath.Join(dir, previous), readingRoot); e != nil {
			return nil, e
		}
	}
	if e := os.MkdirAll(filepath.Join(dir, "media"), 0700); e != nil {
		return nil, e
	}
	if e := os.MkdirAll(filepath.Join(dir, "logs"), 0700); e != nil {
		return nil, e
	}
	s := &Store{dir: dir, readingRoot: readingRoot, rdsRoot: rdsRoot, state: defaults(), recent: map[string]time.Time{}}
	s.loadOperatorGrade()
	b, e := os.ReadFile(filepath.Join(dir, "cadastro.json"))
	if e == nil {
		// Cadastro antigo não contém o marcador; sem zerá-lo, o valor
		// inicial de defaults() impediria a migração da vinheta.
		s.state.JingleDefaultsMigrated = false
		if e = json.Unmarshal(b, &s.state); e != nil {
			return nil, fmt.Errorf("cadastro ilegível; preserve os arquivos e restaure cadastro-anterior.json: %w", e)
		}
		// Old installations have no routing fields. Merge their settings onto defaults.
		var legacy struct {
			Settings       json.RawMessage `json:"settings"`
			SpeechCommands json.RawMessage `json:"speechCommands"`
		}
		_ = json.Unmarshal(b, &legacy)
		merged := defaults().Settings
		if err := json.Unmarshal(legacy.Settings, &merged); err == nil {
			s.state.Settings = merged
		}
		// Atualiza apenas o antigo perfil padrão. Valores personalizados para
		// vinhetas continuam intactos e podem ser alterados em Ajustes.
		oldJingleDefault := AudioTransition{Crossfade: 0.3, FadeIn: 0.05, FadeOut: 0.2}
		migratedJingleDefaults := !s.state.JingleDefaultsMigrated
		if migratedJingleDefaults && s.state.Settings.Transitions.Jingle == oldJingleDefault {
			s.state.Settings.Transitions.Jingle = defaultAudioTransitions().Jingle
		}
		s.state.JingleDefaultsMigrated = true
		if s.state.CartOptions == nil {
			s.state.CartOptions = defaultCartOptions()
		}
		// The second bank is an additive migration. Never modify existing
		// assignments, colors, shortcuts or audio in the original 12 buttons.
		if s.state.Carts2 == nil {
			s.state.Carts2 = make([]string, 12)
		}
		if s.state.CartOptions2 == nil {
			s.state.CartOptions2 = make([]CartOption, 12)
		}
		if s.state.CartTabNames == nil {
			s.state.CartTabNames = []string{"BOTÕES 1", "BOTÕES 2"}
		}
		// A legacy station may have assigned P, N or T to a cart before these
		// controls existed. Keep that cart binding and disable only the new
		// conflicting action until the operator chooses a free shortcut.
		for _, key := range []*string{&s.state.Settings.Shortcuts.Play, &s.state.Settings.Shortcuts.Pause, &s.state.Settings.Shortcuts.Next, &s.state.Settings.Shortcuts.Stop, &s.state.Settings.Shortcuts.Center} {
			for _, cart := range s.state.CartOptions {
				if *key != "" && *key == cart.Shortcut {
					*key = ""
					break
				}
			}
		}
		if s.state.Roots == nil {
			s.state.Roots = []FolderRoot{}
		}
		if s.state.FolderIcons == nil {
			s.state.FolderIcons = map[string]string{}
		}
		if s.state.SmartScripts == nil {
			s.state.SmartScripts = defaultSmartScripts()
			for i := range s.state.SmartScripts {
				s.state.SmartScripts[i].Code = ""
			} // Avoid conflicting with an older user's codes.
		}
		if s.state.SmartAuto.Interval == 0 {
			s.state.SmartAuto.Interval = 3
		}
		if s.state.SmartAuto.ScriptID == "" {
			s.state.SmartAuto.ScriptID = "musical"
		}
		if s.state.Played == nil {
			s.state.Played = []PlaybackRecord{}
		}
		if s.state.Readings == nil {
			s.state.Readings = []LiveReading{}
		}
		if s.state.AudioFolders == nil {
			s.state.AudioFolders = []AudioFolder{}
		}
		if s.state.Campaigns == nil {
			s.state.Campaigns = []CommercialCampaign{}
		}
		if s.state.ProgramTemplates == nil {
			s.state.ProgramTemplates = []ProgramTemplate{}
		}
		if s.state.TTSPresets == nil {
			s.state.TTSPresets = []TTSPreset{}
		}
		if s.state.ActivePlaybacks == nil {
			s.state.ActivePlaybacks = map[string]PlaybackRecord{}
		}
		if s.state.PlanOverrides == nil {
			s.state.PlanOverrides = map[string]string{}
		}
		if s.state.PlanChoicePins == nil {
			s.state.PlanChoicePins = map[string]PlanChoicePin{}
		}
		if s.state.DisabledBlockAnchors == nil {
			s.state.DisabledBlockAnchors = map[string]DisabledBlockAnchor{}
		}
		if s.state.Version != 1 || len(s.state.Carts) != 12 || s.state.Runs == nil {
			return nil, errors.New("cadastro incompatível ou incompleto")
		}
		// Seed commands only for older installations, preserving every existing code.
		migratedSpeech := len(legacy.SpeechCommands) == 0 && !s.state.ManualCodesOnly
		if migratedSpeech {
			seedSpeechCommands(&s.state)
		}
		if s.state.SpeechCommands == nil {
			s.state.SpeechCommands = []SpeechCommand{}
		}
		if s.state.SpeechAutomation.Rules == nil {
			s.state.SpeechAutomation.Rules = []SpeechVoiceRule{}
		}
		changed, e := ensureTrackCodes(&s.state)
		if e != nil {
			return nil, e
		}
		smartChanged := ensureSmartScriptCodes(&s.state)
		if s.state.Auto.NextKind == "" {
			s.state.Auto.NextKind = "music"
		}
		if e = s.validateState(); e != nil {
			return nil, e
		}
		if changed || smartChanged || migratedSpeech || migratedJingleDefaults {
			if e = s.saveLocked(); e != nil {
				return nil, e
			}
		}
	} else if errors.Is(e, os.ErrNotExist) {
		// A new laboratory profile is intentionally blank. The operator creates
		// folders, TXT codes and voice commands only when they want them.
		if !runningGoTests() {
			cleanManualProfile(&s.state)
		}
	} else {
		return nil, e
	}
	if root := strings.TrimSpace(s.state.Settings.MediaRoot); root != "" {
		selected := filepath.Join(root, "Textos")
		if info, err := os.Stat(selected); err == nil && info.IsDir() {
			if err := migrateLegacyReadings(s.readingRoot, selected); err != nil {
				return nil, err
			}
		}
	}
	if readings, err := s.readingCatalog(&s.state); err != nil {
		return nil, err
	} else if !reflect.DeepEqual(readings, s.state.Readings) {
		s.state.Readings = readings
		if err := s.saveLocked(); err != nil {
			return nil, err
		}
	}
	// Reconstruct repetition history without claiming that a start means completed playback.
	events, _ := s.eventsLocked(50000)
	for _, ev := range events {
		if ev.Action == "inicio" && ev.Channel == "programa" {
			t, _ := time.Parse(time.RFC3339, ev.Time)
			if t.After(s.recent[ev.TrackID]) {
				s.recent[ev.TrackID] = t
			}
		}
	}
	if s.recoverPlayback(events) {
		if e := s.saveLocked(); e != nil {
			return nil, e
		}
	}
	// Reopening the application must never scramble the clock order. Do not
	// discard overdue blocks: the operator decides what to skip after delays.
	if !runningGoTests() {
		before := append([]Entry(nil), s.state.Queue...)
		sortClockQueue(&s.state)
		if !reflect.DeepEqual(before, s.state.Queue) {
			if e := s.saveLocked(); e != nil {
				return nil, e
			}
		}
	}
	// No catalog bootstrap or auto-import at startup: the root is selected by
	// the operator and every radio folder must be explicitly registered.
	// Read registered music/jingle folders before TXT builds its next queue.
	// Selection must never scan a folder during an on-air handover.
	if !runningGoTests() {
		s.refreshAudioFolderCatalog(time.Now())
	}
	if e := s.update(func(st *State) error {
		st.Settings.AutoFill = false // LAB 2L: disable standalone auto-fill on upgrade.
		preselectQueuedAudio(st, time.Now())
		return nil
	}); e != nil {
		return nil, e
	}
	return s, nil
}
func (s *Store) validateState() error {
	if err := validCommercialGroups(&s.state); err != nil {
		return err
	}
	if err := validStudioLayout(s.state.StudioLayout); err != nil {
		return err
	}
	if s.state.Tracks == nil || s.state.Queue == nil || s.state.Schedules == nil || !validSettings(s.state.Settings) {
		return errors.New("cadastro incompleto ou configurações inválidas")
	}
	if len(s.state.Carts) != 12 {
		return errors.New("cadastro de botões incompleto")
	}
	if err := validateCartOptions(s.state.CartOptions); err != nil {
		return err
	}
	if len(s.state.Carts2) != 12 {
		return errors.New("segunda aba de botões incompleta")
	}
	if err := validateCartOptions(s.state.CartOptions2); err != nil {
		return err
	}
	if err := validateCartTabNames(s.state.CartTabNames); err != nil {
		return err
	}
	ids := map[string]bool{}
	for _, t := range s.state.Tracks {
		if validateAudioEdit(t.Edit, 0) != nil {
			return errors.New("edição de áudio inválida no cadastro")
		}
		if validateAudioChorus(t.Chorus, t.Duration) != nil {
			return errors.New("refrão inválido no cadastro")
		}
		if t.ID == "" || ids[t.ID] || !validKind(t.Kind) || !filepath.IsAbs(t.Path) {
			return errors.New("cadastro contém áudio inválido")
		}
		ids[t.ID] = true
	}
	for _, t := range s.state.Tracks {
		if err := validateAudioStamp(&s.state, t, false); err != nil {
			return err
		}
	}
	if id := s.state.Settings.ClockPresetID; id != "" {
		if _, ok := presetIn(&s.state, id); !ok {
			return errors.New("voz TTS da hora certa não encontrada")
		}
	}
	if err := validateSpeechAutomation(&s.state, s.state.SpeechAutomation); err != nil {
		return err
	}
	for _, c := range s.state.SpeechCommands {
		if err := validateSpeechCommand(&s.state, c); err != nil {
			return err
		}
		for _, script := range s.state.SmartScripts {
			if err := validateSmartScript(&s.state, script); err != nil {
				return err
			}
		}
	}
	for _, p := range s.state.ProgramTemplates {
		if p.ID == "" {
			return errors.New("roteiro sem identificação")
		}
		if err := validateProgramTemplate(&s.state, p); err != nil {
			return err
		}
	}
	for _, q := range s.state.Queue {
		if !entryExists(&s.state, q.TrackID) || q.ID == "" {
			return errors.New("fila contém referência inválida")
		}
	}
	for _, id := range s.state.Carts {
		if id != "" && !ids[id] {
			return errors.New("disparo contém referência inválida")
		}
	}
	for _, id := range s.state.Carts2 {
		if id != "" && !ids[id] {
			return errors.New("disparo da segunda aba contém referência inválida")
		}
	}
	for _, sc := range s.state.Schedules {
		if validateSchedule(sc) != nil {
			return errors.New("bloco agendado inválido")
		}
		for _, id := range sc.TrackIDs {
			if !entryExists(&s.state, id) {
				return errors.New("bloco contém referência inválida")
			}
		}
	}
	for _, c := range s.state.Campaigns {
		if validateCampaign(c) != nil {
			return errors.New("programação comercial inválida")
		}
		found := commercialCampaignTarget(&s.state, c.TrackID)
		if !found {
			return errors.New("comercial programado não encontrado")
		}
	}
	return nil
}
func (s *Store) saveLocked() error {
	b, e := json.MarshalIndent(s.state, "", "  ")
	if e != nil {
		return e
	}
	path := filepath.Join(s.dir, "cadastro.json")
	f, e := os.CreateTemp(s.dir, "cadastro-*.tmp")
	if e != nil {
		return e
	}
	tmp := f.Name()
	defer os.Remove(tmp)
	if _, e = f.Write(b); e == nil {
		e = f.Sync()
	}
	ce := f.Close()
	if e == nil {
		e = ce
	}
	if e != nil {
		return e
	}
	if old, err := os.ReadFile(path); err == nil {
		if e = os.WriteFile(filepath.Join(s.dir, "cadastro-anterior.json"), old, 0600); e != nil {
			return e
		}
	}
	return os.Rename(tmp, path)
}
func (s *Store) update(fn func(*State) error) error {
	s.mu.Lock()
	defer s.mu.Unlock()
	before, _ := json.Marshal(s.state)
	restore := func() { var previous State; _ = json.Unmarshal(before, &previous); s.state = previous }
	if e := fn(&s.state); e != nil {
		restore()
		return e
	}
	if _, e := ensureTrackCodes(&s.state); e != nil {
		restore()
		return e
	}
	ensureSmartScriptCodes(&s.state)
	if e := s.saveLocked(); e != nil {
		restore()
		return e
	}
	return nil
}
func (s *Store) trackLocked(id string) (Track, bool) {
	for _, t := range s.state.Tracks {
		if t.ID == id {
			return t, true
		}
	}
	return Track{}, false
}
func validKind(k string) bool {
	switch k {
	case "music", "jingle", "commercial", "news", "voice", "bed":
		return true
	}
	return false
}
func supported(path string) bool {
	switch strings.ToLower(filepath.Ext(path)) {
	case ".mp3", ".wav", ".ogg", ".m4a", ".aac", ".flac", ".opus":
		return true
	}
	return false
}
func pathKey(p string) string {
	if isWindows() {
		return strings.ToLower(filepath.Clean(p))
	}
	return filepath.Clean(p)
}
func trackFromPath(p, kind string) Track {
	title := strings.TrimSuffix(filepath.Base(p), filepath.Ext(p))
	artist := ""
	if parts := strings.SplitN(title, " - ", 2); len(parts) == 2 {
		artist = strings.TrimSpace(parts[0])
		title = strings.TrimSpace(parts[1])
	}
	return Track{ID: uid(), Path: p, Title: title, Artist: artist, Kind: kind, AddedAt: time.Now().Format(time.RFC3339)}
}

// A registered radio folder defines its audio type. A click on a file in
// VINHETAS cannot accidentally register it as "music" just because the DJ
// previously browsed another folder. The deepest matching shortcut wins.
func kindForRegisteredPath(st *State, path, fallback string) string {
	bestKind, bestLength := fallback, -1
	consider := func(dir, kind string) {
		if !validKind(kind) || dir == "" {
			return
		}
		rel, err := filepath.Rel(dir, path)
		if err != nil || rel == "." || filepath.IsAbs(rel) || rel == ".." || strings.HasPrefix(rel, ".."+string(filepath.Separator)) {
			return
		}
		if len(dir) > bestLength {
			bestKind, bestLength = kind, len(dir)
		}
	}
	for _, root := range st.Roots {
		consider(root.Path, root.Kind)
	}
	for _, folder := range st.AudioFolders {
		consider(folder.Path, folder.Kind)
	}
	return bestKind
}
func collectAudio(root string) ([]string, error) {
	root, e := filepath.Abs(root)
	if e != nil {
		return nil, e
	}
	info, e := os.Stat(root)
	if e != nil {
		return nil, e
	}
	if !info.IsDir() {
		return nil, errors.New("informe uma pasta")
	}
	result := []string{}
	e = filepath.WalkDir(root, func(p string, d fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		if d.Type()&os.ModeSymlink != 0 {
			return nil
		}
		if !d.IsDir() && supported(p) {
			result = append(result, p)
			if len(result) > 50000 {
				return errors.New("limite de 50.000 arquivos por importação")
			}
		}
		return nil
	})
	return result, e
}
func (s *Store) addFiles(paths []string, kind string, enqueue bool) (int, error) {
	n := 0
	e := s.update(func(st *State) error {
		if !validKind(kind) {
			return errors.New("categoria inválida")
		}
		existing := map[string]string{}
		for _, t := range st.Tracks {
			existing[pathKey(t.Path)] = t.ID
		}
		for _, p := range paths {
			abs, e := filepath.Abs(p)
			if e != nil {
				return e
			}
			info, e := os.Stat(abs)
			if e != nil || !info.Mode().IsRegular() || !supported(abs) {
				continue
			}
			id := existing[pathKey(abs)]
			actualKind := kindForRegisteredPath(st, abs, kind)
			if id == "" {
				t := trackFromPath(abs, actualKind)
				st.Tracks = append(st.Tracks, t)
				existing[pathKey(abs)] = t.ID
				id = t.ID
				n++
			} else if kindForRegisteredPath(st, abs, "") != "" {
				// This covers a previous wrong manual import from a recognized
				// folder, but never changes a track's identity or file path.
				for i := range st.Tracks {
					if st.Tracks[i].ID == id {
						st.Tracks[i].Kind = actualKind
						break
					}
				}
			}
			if enqueue {
				st.Queue = append(st.Queue, Entry{ID: uid(), TrackID: id, Source: "M3U"})
			}
		}
		return nil
	})
	return n, e
}
func readM3U(path string) ([]string, int, error) {
	f, e := os.Open(path)
	if e != nil {
		return nil, 0, e
	}
	defer f.Close()
	sc := bufio.NewScanner(f)
	sc.Buffer(make([]byte, 4096), 1024*1024)
	found := []string{}
	missing := 0
	for sc.Scan() {
		line := strings.TrimSpace(strings.TrimPrefix(sc.Text(), "\ufeff"))
		if line == "" || strings.HasPrefix(line, "#") {
			continue
		}
		if strings.Contains(line, "://") {
			missing++
			continue
		}
		if !filepath.IsAbs(line) {
			line = filepath.Join(filepath.Dir(path), line)
		}
		info, e := os.Stat(line)
		if e != nil || !info.Mode().IsRegular() || !supported(line) {
			missing++
			continue
		}
		found = append(found, line)
	}
	return found, missing, sc.Err()
}
func (s *Store) eventLocked(ev Event) error {
	ev.Time = time.Now().Format(time.RFC3339Nano)
	if t, ok := s.trackLocked(ev.TrackID); ok && ev.Title == "" {
		ev.Title = t.Title
	}
	b, e := json.Marshal(ev)
	if e != nil {
		return e
	}
	f, e := os.OpenFile(filepath.Join(s.dir, "logs", time.Now().Format("2006-01-02")+".jsonl"), os.O_CREATE|os.O_APPEND|os.O_WRONLY, 0600)
	if e != nil {
		return e
	}
	defer f.Close()
	if _, e = f.Write(append(b, '\n')); e != nil {
		return e
	}
	if e = f.Sync(); e != nil {
		return e
	}
	if ev.Action == "inicio" && ev.Channel == "programa" {
		s.recent[ev.TrackID] = time.Now()
	}
	if e := s.recordPlaybackLocked(ev); e != nil {
		return e
	}
	if ev.Action == "inicio" && ev.Channel == "programa" {
		t, ok := s.trackLocked(ev.TrackID)
		if ev.BlockKind == "commercial" || (ok && t.Kind == "commercial") {
			if s.state.Settings.RDSCommercialEnabled {
				if e := s.writeRDSLine(s.state.Settings.RDSCommercialText); e != nil {
					log.Printf("RDS: não foi possível publicar a mensagem do intervalo: %v", e)
				}
			}
		} else if ok && t.Kind == "music" {
			if e := s.writeCurrentMusicRDS(t); e != nil {
				// A streaming metadata failure must never interrupt on-air audio.
				log.Printf("RDS: não foi possível atualizar a música atual: %v", e)
			}
		}
	}
	return nil
}
func (s *Store) eventsLocked(limit int) ([]Event, error) {
	result := []Event{}
	files, _ := filepath.Glob(filepath.Join(s.dir, "logs", "*.jsonl"))
	// Latest 7 log days are enough for the UI and anti-repeat window.
	if len(files) > 7 {
		files = files[len(files)-7:]
	}
	for _, p := range files {
		f, e := os.Open(p)
		if e != nil {
			return nil, e
		}
		sc := bufio.NewScanner(f)
		sc.Buffer(make([]byte, 4096), 1024*1024)
		for sc.Scan() {
			var ev Event
			if json.Unmarshal(sc.Bytes(), &ev) == nil {
				result = append(result, ev)
			}
		}
		e = sc.Err()
		f.Close()
		if e != nil {
			return nil, e
		}
	}
	if len(result) > limit {
		result = result[len(result)-limit:]
	}
	return result, nil
}
func (s *Store) candidateLocked(now time.Time) (Track, bool) {
	candidates := []Track{}
	artists := map[string]bool{}
	window := time.Duration(s.state.Settings.RepeatMinutes) * time.Minute
	if window > 0 {
		for _, t := range s.state.Tracks {
			if now.Sub(s.recent[t.ID]) < window && t.Artist != "" {
				artists[strings.ToLower(t.Artist)] = true
			}
		}
	}
	for _, t := range s.state.Tracks {
		if t.Kind != "music" {
			continue
		}
		if window > 0 && (now.Sub(s.recent[t.ID]) < window || artists[strings.ToLower(t.Artist)]) {
			continue
		}
		if st, e := os.Stat(t.Path); e == nil && st.Mode().IsRegular() {
			candidates = append(candidates, t)
		}
	}
	if len(candidates) == 0 {
		return Track{}, false
	}
	b := make([]byte, 4)
	_, _ = rand.Read(b)
	n := (uint32(b[0])<<24 | uint32(b[1])<<16 | uint32(b[2])<<8 | uint32(b[3]))
	return candidates[int(n%uint32(len(candidates)))], true
}
func validateSchedule(q Schedule) error {
	if strings.TrimSpace(q.Name) == "" || len(q.Name) > 150 || len(q.TrackIDs) == 0 || len(q.Days) == 0 {
		return errors.New("preencha nome, dias e áudios do bloco")
	}
	if _, e := time.Parse("15:04", q.At); e != nil {
		return errors.New("horário inválido")
	}
	for _, d := range q.Days {
		if d < 0 || d > 6 {
			return errors.New("dia inválido")
		}
	}
	for _, d := range []string{q.From, q.Until} {
		if d != "" {
			if _, e := time.Parse("2006-01-02", d); e != nil {
				return errors.New("data inválida")
			}
		}
	}
	if q.From != "" && q.Until != "" && q.From > q.Until {
		return errors.New("vigência final anterior à inicial")
	}
	return nil
}
func (s *Store) due(now time.Time) (int, error) { n, _, e := s.dueWith(now, nil); return n, e }
func (s *Store) dueWith(now time.Time, extra []Schedule) (int, bool, error) {
	return s.dueWithPreference(now, extra, false, false)
}
func (s *Store) dueWithPreference(now time.Time, extra []Schedule, txtGrade, txtMap bool) (int, bool, error) {
	// On a valid TXT day, the TXT source owns that category. A legacy
	// manually-created block or campaign must not silently duplicate it.
	merge := func(st *State) []Schedule {
		all := make([]Schedule, 0, len(st.Schedules)+len(extra))
		for _, q := range st.Schedules {
			isAd := q.BlockKind == "commercial" || referenceBlockKind(st, q.TrackIDs) == "commercial"
			if ((txtMap || st.Settings.MapPlanEnabled) && isAd) || (txtGrade && !isAd) {
				continue
			}
			all = append(all, q)
		}
		for _, q := range extra {
			if txtMap && strings.HasPrefix(q.ID, "ad-") {
				continue
			}
			all = append(all, q)
		}
		return all
	}
	s.mu.Lock()
	all := merge(&s.state)
	any := false
	for _, q := range all {
		if s.state.PlanOverrides[q.ID+"/"+now.Format("2006-01-02")] == "" && scheduleDue(q, s.state.Runs, now) {
			any = true
			break
		}
	}
	s.mu.Unlock()
	if !any {
		return 0, false, nil
	}
	count := 0
	hard := false
	day := now.Format("2006-01-02")
	clock := now.Format("15:04")
	e := s.update(func(st *State) error {
		all := merge(st)
		pending := []Entry{}
		urgent := []Entry{}
		choicePools := map[string][]Track{}
		for _, q := range all {
			if st.PlanOverrides[q.ID+"/"+day] != "" || !scheduleDue(q, st.Runs, now) {
				continue
			}
			entries := []Entry{}
			kind := referenceBlockKind(st, q.TrackIDs)
			if q.BlockKind == "commercial" {
				kind = "commercial"
			}
			blockID, blockName := q.ID+"/"+day, q.Name
			// All campaigns due at this minute are one uninterrupted commercial break.
			if kind == "commercial" && strings.HasPrefix(q.ID, "ad-") {
				blockID = "commercial/" + day + "/" + clock
				blockName = "Bloco comercial · " + clock
			}
			choices := make([]string, len(q.TrackIDs))
			if strings.HasPrefix(q.ID, "txt-") {
				choices = pinnedTXTChoices(st, q.TrackIDs, q.ID, day, choicePools)
			if selected, ok := s.livePlanChoicesLocked(q.ID+"/"+day, q.TrackIDs); ok {
				choices = selected
			}
			}
			positions := make([]int, 0, len(q.TrackIDs))
			if strings.HasPrefix(q.ID, "txt-") {
				positions, _, _ = txtDurationPositions(st, q.TrackIDs, choices, kind)
			} else {
				for i := range q.TrackIDs {
					positions = append(positions, i)
				}
			}
			for _, pos := range positions {
				id := q.TrackIDs[pos]
				if !entryExists(st, id) {
					// One deleted registration must never cancel the other
					// commercials and scheduled blocks due this minute.
					log.Printf("agendamento %q: áudio/código %q ausente; item ignorado", q.Name, id)
					continue
				}
				policyKind := kind
				if q.BlockKind == "commercial" || q.BlockKind == "musical" {
					policyKind = q.BlockKind
				}
				if err := checkGradePlacement(st, policyKind, id); err != nil {
					log.Printf("agendamento %q: %v; item ignorado", q.Name, err)
					continue
				}
				entries = append(entries, Entry{ID: uid(), TrackID: id, SelectedTrackID: choices[pos], Source: q.Name + " · " + clock, BlockID: blockID, BlockName: blockName, BlockKind: kind, ScheduledAt: scheduleTimestamp(q.At, now).Format(time.RFC3339)})
			}
			// Mark even an empty slot as processed, so the same invalid
			// reference cannot retry every second for the whole minute.
			st.Runs[q.ID+"/"+day] = true
			if len(entries) == 0 {
				log.Printf("agendamento %q: bloco vazio após ignorar itens ausentes", q.Name)
				continue
			}
			entries = autoLocutionEntries(st, scheduleTimestamp(q.At, now), entries)
			if q.HardStart {
				urgent = append(urgent, entries...)
				hard = true
			} else {
				pending = append(pending, entries...)
			}
			count++
		}
		pending = commercialFirstGroups(append(urgent, pending...))
		position := 0
		if !hard && len(st.Queue) > 0 && st.Queue[0].BlockID != "" {
			for _, active := range st.ActivePlaybacks {
				if active.BlockID == st.Queue[0].BlockID {
					for position < len(st.Queue) && st.Queue[position].BlockID == active.BlockID {
						position++
					}
					break
				}
			}
		}
		// A musical !HH:MM never jumps ahead of a MAPA block already
		// queued for the same minute. If that commercial is on air,
		// let it finish instead of interrupting the middle of its break.
		if hard && len(pending) > 0 && pending[0].BlockKind != "commercial" {
			for i, queued := range st.Queue {
				if queued.BlockKind != "commercial" || queued.ScheduledAt == "" {
					continue
				}
				when, e := time.Parse(time.RFC3339, queued.ScheduledAt)
				if e != nil || when.Format("2006-01-02 15:04") != now.Format("2006-01-02 15:04") {
					continue
				}
				position = i
				for position < len(st.Queue) && st.Queue[position].BlockID == queued.BlockID {
					position++
				}
				break
			}
			for _, active := range st.ActivePlaybacks {
				if active.BlockKind == "commercial" && (strings.Contains(active.BlockName, " · "+clock) || strings.HasSuffix(active.Source, " · "+clock)) {
					hard = false
					break
				}
			}
		}
		if hard {
			// Explicit !HH:MM blocks are the only exception allowed to
			// interrupt a current sequence on the exact clock minute.
			insertEntries(st, position, pending)
		} else {
			// Normal MAPA/GRADE blocks are queued by their timestamp, not
			// pushed ahead of an interview-delayed block already waiting.
			for _, group := range scheduledGroups(pending) {
				insertTXTBlockOrdered(st, group, true)
			}
		}
		cutoff := now.AddDate(0, 0, -31).Format("2006-01-02")
		for k := range st.Runs {
			if p := strings.Split(k, "/"); len(p) == 2 && p[1] < cutoff {
				delete(st.Runs, k)
			}
		}
		for k := range st.PlanOverrides {
			if len(k) >= 10 && k[len(k)-10:] < cutoff {
				delete(st.PlanOverrides, k)
			}
		}
		for k := range st.PlanChoicePins {
			if len(k) >= 10 && k[len(k)-10:] < cutoff {
				delete(st.PlanChoicePins, k)
			}
		}
		for k := range st.DisabledBlockAnchors {
			if len(k) >= 10 && k[len(k)-10:] < cutoff {
				delete(st.DisabledBlockAnchors, k)
			}
		}
		return nil
	})
	return count, hard, e
}
func scheduleDue(q Schedule, runs map[string]bool, now time.Time) bool {
	day := now.Format("2006-01-02")
	if !q.Enabled || q.At != now.Format("15:04") || runs[q.ID+"/"+day] || (q.From != "" && day < q.From) || (q.Until != "" && day > q.Until) {
		return false
	}
	for _, d := range q.Days {
		if d == int(now.Weekday()) {
			return true
		}
	}
	return false
}
func validSettings(v Settings) bool {
	if v.VoiceBedVolume != nil && (!finite(*v.VoiceBedVolume) || *v.VoiceBedVolume < 0 || *v.VoiceBedVolume > 1) { return false }
	if err := validateProgramGuide(v.ProgramGuide); err != nil {
		return false
	}
	stamp := v.StampAutomation
	if stamp.Mode != "" && stamp.Mode != "off" && stamp.Mode != "fixed" && stamp.Mode != "random" && stamp.Mode != "artist" {
		return false
	}
	if !finite(stamp.At) || stamp.At < 0 || stamp.At > 86400 || !finite(stamp.Gain) || stamp.Gain < 0 || stamp.Gain > 2 || !finite(stamp.Duck) || stamp.Duck < 0 || stamp.Duck > 1 {
		return false
	}
	if len(stamp.TrackID) > 128 {
		return false
	}
	if validateKeyboardShortcuts(v.Shortcuts) != nil {
		return false
	}
	for _, transition := range []AudioTransition{v.Transitions.Music, v.Transitions.Jingle, v.Transitions.Commercial, v.Transitions.Voice, v.Transitions.TTS, v.Transitions.News, v.Transitions.Bed} {
		if !finite(transition.Crossfade) || !finite(transition.FadeIn) || !finite(transition.FadeOut) || transition.Crossfade < 0 || transition.Crossfade > 15 || transition.FadeIn < 0 || transition.FadeIn > 20 || transition.FadeOut < 0 || transition.FadeOut > 20 {
			return false
		}
	}
	if v.PlanHours != 0 && v.PlanHours != 1 && v.PlanHours != 2 && v.PlanHours != 3 && v.PlanHours != 12 && v.PlanHours != 24 && v.PlanHours != 48 && v.PlanHours != 72 {
		return false
	}
	if v.GradeBlockMinutes < 0 || v.GradeBlockMinutes > 180 || v.MapBlockMinutes < 0 || v.MapBlockMinutes > 180 || v.BlockOverrunSeconds < 0 || v.BlockOverrunSeconds > 300 {
		return false
	}
	if validClockConfig(clockConfig(v)) != nil {
		return false
	}
	if len(v.TextPlanPath) > 4096 || len(v.MapPlanPath) > 4096 || len(v.ClockVoice) > 500 || len(v.MediaRoot) > 4096 || strings.ContainsAny(v.MediaRoot, "\x00\r\n") || (v.MediaRoot != "" && !filepath.IsAbs(v.MediaRoot)) {
		return false
	}
	if len([]rune(v.RDSCommercialText)) > 180 || (v.RDSCommercialEnabled && strings.TrimSpace(v.RDSCommercialText) == "") {
		return false
	}
	for _, selected := range []string{v.OfficialEngine, v.ButtonsEngine, v.CueEngine, v.AuxEngine} {
		if selected != "" && selected != "wasapi" && selected != "web" {
			return false
		}
	}
	for _, selected := range []string{v.WASAPIOfficialDevice, v.WASAPIButtonsDevice, v.WASAPICueDevice, v.WASAPIAuxDevice} {
		if len(selected) > 512 || strings.ContainsAny(selected, "\x00\r\n") {
			return false
		}
	}
	for output, label := range v.OutputLabels {
		if output != "official" && output != "buttons" && output != "cue" && output != "aux" {
			return false
		}
		if len([]rune(label)) > 24 || strings.ContainsAny(label, "\x00\r\n<>") {
			return false
		}
	}
	return finite(v.Crossfade) && finite(v.FadeIn) && finite(v.FadeOut) && finite(v.ChorusSeconds) && finite(v.Master) && finite(v.GradeVolume) && v.GradeVolume >= 0 && v.GradeVolume <= 1 && finite(v.Duck) && finite(v.Bed) && finite(v.VoiceVolume) && v.VoiceVolume >= 0 && v.VoiceVolume <= 1 && finite(v.ButtonsVolume) && finite(v.CueVolume) && finite(v.AuxVolume) && v.ButtonsVolume >= 0 && v.ButtonsVolume <= 1 && v.CueVolume >= 0 && v.CueVolume <= 1 && v.AuxVolume >= 0 && v.AuxVolume <= 1 && len(v.OfficialDevice) <= 512 && len(v.ButtonsDevice) <= 512 && len(v.CueDevice) <= 512 && len(v.AuxDevice) <= 512 && v.Crossfade >= 0 && v.Crossfade <= 15 && v.FadeIn >= 0 && v.FadeIn <= 20 && v.FadeOut >= 0 && v.FadeOut <= 20 && (v.ChorusSeconds == 0 || v.ChorusSeconds >= 3) && v.ChorusSeconds <= 90 && v.Master >= 0 && v.Master <= 1 && v.Duck >= 0 && v.Duck <= 1 && v.Bed >= 0 && v.Bed <= 1 && v.RepeatMinutes >= 0 && v.RepeatMinutes <= 1440
}
func finite(v float64) bool { return !math.IsNaN(v) && !math.IsInf(v, 0) }
