package main

import (
	"bytes"
	"fmt"
	"os"
	"path"
	"path/filepath"
	"regexp"
	"strings"
)

// The folders are empty on installation. The operator may copy songs, ads,
// jingles and TXT files into them; no existing material is moved or replaced.
// Keep these names stable: they become paths in the station's saved shortcuts.
type mediaCatalogSpec struct {
	path, name, kind, group string
	visible                 bool
}

var radioMediaCatalog = []mediaCatalogSpec{
	{"MUSICAS", "Músicas", "music", "music", true},
	{"VINHETAS", "Vinhetas", "jingle", "jingles", true},
	{"VINHETAS_FALADAS", "Vinhetas faladas", "jingle", "jingles", true},
	{"VINHETAS_CANTADAS", "Vinhetas cantadas", "jingle", "jingles", true},
	{"VINHETAS_INSTITUCIONAIS", "Vinhetas institucionais", "jingle", "jingles", false},
	{"COMERCIAIS", "Comerciais", "commercial", "general", true},
	{"SPOTS", "Spots comerciais", "commercial", "general", true},
	{"JINGLES", "Jingles comerciais", "commercial", "general", true},
	{"CHAMADAS", "Chamadas", "jingle", "jingles", true},
	{"CARIMBOS", "Carimbos", "jingle", "jingles", true},
	{"LOCUCOES", "Locuções", "voice", "voice", true},
	{"LOCUCOES_GRAVADAS", "Locuções gravadas", "voice", "voice", true},
	{"LOCUCOES_TTS", "Locuções TTS", "voice", "voice", true},
	{"TRILHAS", "Trilhas", "bed", "beds", true},
	{"TRILHAS_LOCUCAO", "Trilhas de locução", "bed", "beds", true},
	{"TRILHAS_MUSICAIS", "Trilhas musicais", "bed", "beds", true},
	{"HORA_CERTA", "Hora certa gravada · HHMM", "voice", "voice", true},
	{"EFEITOS_SONOROS", "Efeitos sonoros", "jingle", "jingles", false},
	{"NOTICIAS_E_BOLETINS", "Notícias e boletins", "news", "voice", false},
	{"GRADE", "GRADE · musical TXT", "music", "general", true},
	{"MAPA", "MAPA · comercial TXT", "commercial", "general", true},
	{"TEXTOS", "Textos e roteiros", "reading", "general", true},
	{"ROTEIROS", "Roteiros de programas", "reading", "general", false},
	{"AUDIOS_GERADOS", "Áudios gerados", "voice", "voice", false},
	{"EXPORTACOES", "Exportações", "music", "general", false},
}

// Previous versions used nested folders. Map only the original built-in
// shortcuts to their flat replacements; renamed/custom paths are owned by the
// operator and must never be silently modified.
var oldRadioMediaPaths = map[string]string{
	"Músicas": "Audios/Musicas", "Vinhetas": "Audios/Vinhetas",
	"Vinhetas faladas": "Audios/Vinhetas/Faladas", "Vinhetas cantadas": "Audios/Vinhetas/Cantadas",
	"Vinhetas institucionais": "Audios/Vinhetas/Institucionais",
	"Comerciais":              "Audios/Comerciais", "Spots comerciais": "Audios/Comerciais/Spots",
	"Jingles comerciais": "Audios/Comerciais/Jingles", "Chamadas": "Audios/Chamadas",
	"Carimbos": "Audios/Carimbos", "Locuções": "Audios/Locucoes",
	"Locuções gravadas": "Audios/Locucoes/Gravadas", "Locuções TTS": "Audios/Locucoes/TTS",
	"Trilhas": "Audios/Trilhas", "Trilhas de locução": "Audios/Trilhas/Locucao",
	"Trilhas musicais": "Audios/Trilhas/Musicais", "Hora certa gravada · HHMM": "Audios/Hora Certa",
	"Efeitos sonoros": "Audios/Efeitos Sonoros", "Notícias e boletins": "Audios/Noticias e Boletins",
	"GRADE · musical TXT": "Programacao/GRADE", "MAPA · comercial TXT": "Programacao/MAPA",
	"Textos e roteiros": "Programacao/Textos", "Roteiros de programas": "Programacao/Textos/Roteiros",
	"Áudios gerados": "Audios Gerados", "Exportações": "Exportacoes",
}

// Previous portable ZIPs saved bookmarks pointing into extracted release
// folders (1.13.0/CATARINA_FM_v1.13.2/MUSICAS, for example). They are not
// operator-created music libraries and must not accumulate after upgrades.
// Match *only* our catalog names and their exact folder suffix, never an
// arbitrary custom folder merely because its parent contains a version.
var releaseFolderName = regexp.MustCompile(`(?i)^(?:\d+\.\d+\.\d+|catarina[_ -](?:automacao[_ -])?fm[_ -]?v\d+\.\d+(?:\.\d+)?(?:[_ -].*)?)$`)

func normalizedSavedPath(folder string) string {
	return strings.ToLower(path.Clean(strings.ReplaceAll(strings.TrimSpace(folder), `\`, "/")))
}

func internalMediaShortcut(shortcut FolderRoot, rdsRoot, readingRoot string) bool {
	if normalizedSavedPath(shortcut.Path) == normalizedSavedPath(rdsRoot) ||
		normalizedSavedPath(shortcut.Path) == normalizedSavedPath(readingRoot) {
		return true
	}
	name := strings.ToLower(strings.TrimSpace(shortcut.Name))
	// There may be several RDS/LEITURA locations from historical portable
	// builds. Their paths are not audio folders, whatever their version.
	return name == "rds" || strings.HasPrefix(name, "rds ·") ||
		strings.HasPrefix(name, "rds -") || strings.HasPrefix(name, "rds —") ||
		name == "leituras · txt do locutor" || name == "leituras - txt do locutor" ||
		name == "leitura · txt do locutor"
}

func previousReleaseCatalogShortcut(shortcut FolderRoot, currentRoot string) bool {
	folder := normalizedSavedPath(shortcut.Path)
	for _, spec := range radioMediaCatalog {
		if shortcut.Name != spec.name || folder == normalizedSavedPath(catalogDir(currentRoot, spec.path)) {
			continue
		}
		if path.Base(folder) != strings.ToLower(spec.path) {
			continue
		}
		for _, segment := range strings.Split(path.Dir(folder), "/") {
			if releaseFolderName.MatchString(segment) {
				return true
			}
		}
	}
	return false
}

// Unlike an operator-facing audio category, a TXT shortcut needs a valid
// existing file kind for the explorer. Texts are never registered as audio.
func catalogShortcutKind(kind string) string {
	if kind == "reading" {
		return "voice"
	}
	return kind
}

func runningGoTests() bool {
	p, err := os.Executable()
	if err != nil {
		return false
	}
	name := strings.ToLower(filepath.Base(p))
	return strings.HasSuffix(name, ".test") || strings.HasSuffix(name, ".test.exe")
}

func proposedMediaRoot(dataDir string) string {
	if runningGoTests() {
		return filepath.Join(dataDir, "Catarina Automacao FM")
	}
	if exe, err := os.Executable(); err == nil {
		return filepath.Dir(exe)
	}
	return dataDir
}

// The old automatic location is not a user-selected custom directory. Only
// this exact location is eligible for automatic portability migration.
func isPreviousAutomaticMediaRoot(root string) bool {
	home, err := os.UserHomeDir()
	return err == nil && home != "" && pathKey(root) == pathKey(filepath.Join(home, "Documents", "Catarina Automacao FM"))
}

func (s *Store) migratePortableMediaRoot(oldRoot, newRoot string) {
	if pathKey(oldRoot) == pathKey(newRoot) {
		return
	}
	for _, plan := range []struct {
		name  string
		value *string
	}{
		{"GRADE", &s.state.Settings.TextPlanPath}, {"MAPA", &s.state.Settings.MapPlanPath},
	} {
		oldPath, newPath := filepath.Join(oldRoot, plan.name), filepath.Join(newRoot, plan.name)
		if pathKey(*plan.value) == pathKey(oldPath) && copyOldTXTWithoutOverwrite(oldPath, newPath) {
			*plan.value = newPath
		}
	}
	if pathKey(s.state.Settings.ClockFolder) == pathKey(filepath.Join(oldRoot, "HORA_CERTA")) && !catalogHasFiles(filepath.Join(oldRoot, "HORA_CERTA")) {
		s.state.Settings.ClockFolder = filepath.Join(newRoot, "HORA_CERTA")
	}
	// Files are never moved or deleted. Existing bookmarks remain accessible,
	// marked as former folders, while the new portable folders get shortcuts.
	for i := range s.state.Roots {
		r := &s.state.Roots[i]
		if !strings.HasPrefix(pathKey(r.Path), pathKey(oldRoot)+string(filepath.Separator)) {
			continue
		}
		if !strings.Contains(r.Name, "pasta anterior") {
			r.Name += " · pasta anterior"
		}
		if !catalogHasFiles(r.Path) {
			hidden := false
			r.ShowInStudio = &hidden
		}
	}
	s.state.Settings.MediaRoot = newRoot
	// Leave the catalog registration pass enabled for this startup: it adds
	// the new independent bookmarks beside the preserved old ones.
	s.state.MediaFolderLayout = 2
}

func (s *Store) alignBuiltinMediaTypes(root string) bool {
	updated := false
	for i := range s.state.Tracks {
		track := &s.state.Tracks[i]
		for _, spec := range radioMediaCatalog {
			if !validKind(spec.kind) || !supported(track.Path) {
				continue
			}
			folder := catalogDir(root, spec.path)
			rel, err := filepath.Rel(folder, track.Path)
			if err != nil || rel == "." || rel == ".." || filepath.IsAbs(rel) || strings.HasPrefix(rel, ".."+string(filepath.Separator)) {
				continue
			}
			if track.Kind != spec.kind {
				track.Kind = spec.kind
				updated = true
			}
			break
		}
	}
	return updated
}

func catalogDir(root, relative string) string {
	return filepath.Join(root, filepath.FromSlash(relative))
}

func catalogHasFiles(path string) bool {
	items, err := os.ReadDir(path)
	if err != nil {
		return false
	}
	for _, item := range items {
		if !item.IsDir() {
			return true
		}
	}
	return false
}

// TXT is small and station-authored. Keep originals as backups and copy only
// when the destination name is absent or has identical content; a collision
// means the previous, working source remains active.
func copyOldTXTWithoutOverwrite(from, to string) bool {
	items, err := os.ReadDir(from)
	if err != nil {
		return os.IsNotExist(err)
	}
	for _, item := range items {
		if item.IsDir() || !strings.EqualFold(filepath.Ext(item.Name()), ".txt") {
			continue
		}
		oldData, err := os.ReadFile(filepath.Join(from, item.Name()))
		if err != nil {
			return false
		}
		destination := filepath.Join(to, item.Name())
		if existing, err := os.ReadFile(destination); err == nil {
			if !bytes.Equal(existing, oldData) {
				return false
			}
			continue
		} else if !os.IsNotExist(err) {
			return false
		}
		out, err := os.OpenFile(destination, os.O_WRONLY|os.O_CREATE|os.O_EXCL, 0600)
		if err != nil {
			return false
		}
		_, writeErr := out.Write(oldData)
		closeErr := out.Close()
		if writeErr != nil || closeErr != nil {
			return false
		}
	}
	return true
}

func (s *Store) migrateNestedMediaCatalog(root string) {
	if !s.state.MediaFoldersPrepared || s.state.MediaFolderLayout >= 2 {
		return
	}
	// The TXT source is bound to the old path on 1.12 installations. After
	// copying without overwriting, activate the new flat GRADE/MAPA instantly.
	for _, row := range []struct {
		old, next string
		path      *string
	}{
		{"Programacao/GRADE", "GRADE", &s.state.Settings.TextPlanPath},
		{"Programacao/MAPA", "MAPA", &s.state.Settings.MapPlanPath},
	} {
		from, to := catalogDir(root, row.old), catalogDir(root, row.next)
		if pathKey(*row.path) == pathKey(from) && copyOldTXTWithoutOverwrite(from, to) {
			*row.path = to
		}
	}
	oldClock := catalogDir(root, "Audios/Hora Certa")
	if pathKey(s.state.Settings.ClockFolder) == pathKey(oldClock) && !catalogHasFiles(oldClock) {
		s.state.Settings.ClockFolder = catalogDir(root, "HORA_CERTA")
	}
	// Root aggregates are only old navigation headers: keep their folders and
	// all their files on disk, but do not clutter the new one-folder-per-type UI.
	filtered := s.state.Roots[:0]
	for _, shortcut := range s.state.Roots {
		if shortcut.Name == "Áudios da rádio" && pathKey(shortcut.Path) == pathKey(catalogDir(root, "Audios")) ||
			shortcut.Name == "Programação" && pathKey(shortcut.Path) == pathKey(catalogDir(root, "Programacao")) {
			continue
		}
		for _, spec := range radioMediaCatalog {
			old, exists := oldRadioMediaPaths[spec.name]
			if !exists || shortcut.Name != spec.name || pathKey(shortcut.Path) != pathKey(catalogDir(root, old)) {
				continue
			}
			if catalogHasFiles(shortcut.Path) {
				// Keep a user-accessible reference in Ajustes to material copied
				// earlier, without keeping the nested folder on the studio screen.
				shortcut.Name += " · pasta anterior"
				hide := false
				shortcut.ShowInStudio = &hide
			} else {
				shortcut.Path = catalogDir(root, spec.path)
			}
			break
		}
		filtered = append(filtered, shortcut)
	}
	s.state.Roots = filtered
}

// prepareMediaCatalog may be called with an explicit root in integration
// tests. Normal startup uses the previously saved folder or Documents.
func (s *Store) prepareMediaCatalog(explicitRoot string) error {
	root := strings.TrimSpace(explicitRoot)
	if root == "" {
		root = strings.TrimSpace(s.state.Settings.MediaRoot)
	}
	previousRoot := ""
	if explicitRoot == "" && isPreviousAutomaticMediaRoot(root) {
		previousRoot = root
		root = proposedMediaRoot(s.dir)
	}
	if root == "" {
		root = proposedMediaRoot(s.dir)
	}
	if !filepath.IsAbs(root) {
		return fmt.Errorf("a pasta principal de mídia precisa ter caminho completo: %s", root)
	}
	if err := os.MkdirAll(root, 0700); err != nil {
		if s.state.Settings.MediaRoot != "" || explicitRoot != "" {
			return fmt.Errorf("pasta de mídia configurada indisponível: %w", err)
		}
		// A locked Documents directory must not prevent the radio from opening.
		root = filepath.Join(s.dir, "Catarina Automacao FM")
		if err := os.MkdirAll(root, 0700); err != nil {
			return fmt.Errorf("não foi possível preparar as pastas da rádio: %w", err)
		}
	}
	for _, spec := range radioMediaCatalog {
		if err := os.MkdirAll(catalogDir(root, spec.path), 0700); err != nil {
			return fmt.Errorf("criar %s: %w", spec.name, err)
		}
	}
	s.migrateNestedMediaCatalog(root)
	if previousRoot != "" && pathKey(previousRoot) != pathKey(root) {
		s.migratePortableMediaRoot(previousRoot, root)
	}
	// A one-time operator-requested cleanup: hide all existing shortcuts and
	// remove RDS from the audio explorer. The output directory and RDS.txt
	// remain untouched; users can selectively show folders in Ajustes.
	if s.state.MediaFolderLayout < 4 {
		for i := range s.state.Roots {
			hidden := false
			s.state.Roots[i].ShowInStudio = &hidden
		}
		for i := range s.state.AudioFolders {
			hidden := false
			s.state.AudioFolders[i].ShowInStudio = &hidden
		}
	}
	filteredRoots := make([]FolderRoot, 0, len(s.state.Roots))
	seenPaths := make(map[string]bool, len(s.state.Roots))
	removedOldShortcuts := false
	for _, shortcut := range s.state.Roots {
		if internalMediaShortcut(shortcut, s.rdsRoot, s.readingRoot) {
			removedOldShortcuts = true
			continue
		}
		// Legacy shortcuts remain only as paths on disk. Do not expose a
		// second COMERCIAIS/VINHETAS or "pasta anterior" in Ajustes.
		if strings.Contains(shortcut.Name, "· pasta anterior") {
			removedOldShortcuts = true
			continue
		}
		legacyBuiltin := false
		currentBuiltin := false
		for _, spec := range radioMediaCatalog {
			if shortcut.Name == spec.name && pathKey(shortcut.Path) == pathKey(catalogDir(root, spec.path)) {
				currentBuiltin = true
				break
			}
		}
		for name, oldRelative := range oldRadioMediaPaths {
			// On Windows the former Exportacoes and current EXPORTACOES
			// are the same directory (case-insensitive filesystem). Never
			// remove a current shortcut as though it were a legacy one.
			if !currentBuiltin && shortcut.Name == name && pathKey(shortcut.Path) == pathKey(catalogDir(root, oldRelative)) {
				legacyBuiltin = true
				break
			}
		}
		if legacyBuiltin || previousReleaseCatalogShortcut(shortcut, root) {
			removedOldShortcuts = true
			continue
		}
		key := normalizedSavedPath(shortcut.Path)
		if seenPaths[key] {
			removedOldShortcuts = true
			continue
		}
		seenPaths[key] = true
		filteredRoots = append(filteredRoots, shortcut)
	}
	s.state.Roots = filteredRoots
	// Recreate any missing empty folder on later runs, but don't recreate an
	// operator-removed shortcut, change a custom name, or enable a TXT grade.
	if s.state.MediaFolderLayout >= 4 {
		alignedTypes := s.alignBuiltinMediaTypes(root)
		if removedOldShortcuts || alignedTypes {
			return s.saveLocked()
		}
		return nil
	}
	known := make(map[string]bool, len(s.state.Roots))
	for _, r := range s.state.Roots {
		known[pathKey(r.Path)] = true
	}
	add := func(path, name, kind, group string, visible bool) {
		if known[pathKey(path)] {
			return
		}
		// Every newly installed radio folder starts hidden in the studio.
		show := false
		s.state.Roots = append(s.state.Roots, FolderRoot{Path: path, Name: name, Kind: kind, Group: group, ShowInStudio: &show})
		known[pathKey(path)] = true
	}
	for _, spec := range radioMediaCatalog {
		add(catalogDir(root, spec.path), spec.name, catalogShortcutKind(spec.kind), spec.group, spec.visible)
	}
	// RDS and LEITURA are system directories: never register them as audio
	// shortcuts. Their writers already use the independent internal paths.
	if s.state.Settings.TextPlanPath == "" {
		s.state.Settings.TextPlanPath = catalogDir(root, "GRADE")
		// The folder is initially empty. The TXT watcher discovers a weekday
		// file as soon as the operator copies it here, without another setup.
		s.state.Settings.TextPlanEnabled = true
	}
	if s.state.Settings.MapPlanPath == "" {
		s.state.Settings.MapPlanPath = catalogDir(root, "MAPA")
		s.state.Settings.MapPlanEnabled = true
	}
	if s.state.Settings.ClockFolder == "" {
		s.state.Settings.ClockFolder = catalogDir(root, "HORA_CERTA")
	}
	s.state.Settings.MediaRoot = root
	s.state.MediaFoldersPrepared = true
	s.state.MediaFolderLayout = 4
	s.alignBuiltinMediaTypes(root)
	return s.saveLocked()
}
