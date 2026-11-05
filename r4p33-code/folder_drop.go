package main

import (
	"errors"
	"net/http"
	"os"
	"path/filepath"
	"strings"
	"time"
)

// A drop reserves one concrete file immediately, keeping the pool reference so
// saving the queue as a reusable program can retain its random folder slot.
func (a *App) randomFolderFile(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Path      string `json:"path"`
		Ref       string `json:"ref"`
		Kind      string `json:"kind"`
		Recursive bool   `json:"recursive"`
		QueueInsertion
		ReferenceOnly bool `json:"referenceOnly"`
	}
	if !decode(w, r, &q) {
		return
	}
	p := AudioFolder{Path: q.Path, Kind: q.Kind, Recursive: q.Recursive}
	if q.Ref != "" {
		a.store.mu.Lock()
		i := folderIndex(&a.store.state, q.Ref)
		if i >= 0 {
			p = a.store.state.AudioFolders[i]
		}
		a.store.mu.Unlock()
		if i < 0 {
			fail(w, errors.New("pasta não cadastrada"), 400)
			return
		}
	}
	if strings.TrimSpace(p.Path) == "" || !validKind(p.Kind) {
		fail(w, errors.New("informe a pasta e a categoria do áudio"), 400)
		return
	}
	path, err := filepath.Abs(p.Path)
	if err != nil {
		fail(w, err, 400)
		return
	}
	p.Path = path
	paths, err := folderFiles(p)
	if err != nil || len(paths) == 0 {
		fail(w, errors.New("pasta indisponível ou sem arquivos de áudio"), 400)
		return
	}
	var picked Track
	var entry Entry
	err = a.store.update(func(st *State) error {
		position := len(st.Queue)
		if !q.ReferenceOnly {
			var e error
			position, e = insertionPosition(st, q.QueueInsertion)
			if e != nil {
				return e
			}
		}
		index := -1
		for i, old := range st.AudioFolders {
			if (p.ID == "" || p.ID == old.ID) && pathKey(old.Path) == pathKey(p.Path) && old.Kind == p.Kind && old.Recursive == p.Recursive {
				index = i
				p = old
				break
			}
		}
		if q.Ref != "" && (index < 0 || p.ID != strings.TrimPrefix(q.Ref, folderPrefix)) {
			return errors.New("a pasta mudou durante o arraste; tente novamente")
		}
		if index < 0 {
			if st.ManualCodesOnly {
				return errors.New("cadastre esta pasta em Ajustes antes de arrastar áudios; nenhum código é criado automaticamente")
			}
			if len(st.AudioFolders) >= 500 {
				return errors.New("limite de 500 pastas por código")
			}
			p.ID, p.Name, p.Used = uid(), filepath.Base(p.Path), []string{}
			p.Code = "PASTA_" + strings.ToUpper(p.ID[:8])
			st.AudioFolders = append(st.AudioFolders, p)
			index = len(st.AudioFolders) - 1
		}
		mergeFolderFiles(st, p, paths)
		count := 0
		for _, t := range st.Tracks {
			if t.Kind == p.Kind && folderContains(p, t.Path) {
				if info, e := os.Lstat(t.Path); e == nil && info.Mode().IsRegular() {
					count++
				}
			}
		}
		st.AudioFolders[index].Count = count
		if count == 0 {
			return errors.New("a pasta não tem áudio disponível da categoria escolhida")
		}
		if q.ReferenceOnly {
			return nil
		}
		var err error
		picked, err = a.store.selectFolder(st, folderPrefix+p.ID, false, time.Now())
		if err != nil {
			return err
		}
		entry = Entry{ID: uid(), TrackID: picked.ID, PoolRef: folderPrefix + p.ID, Source: "Sorteio · " + p.Name}
		entries := []Entry{entry}
		insertWithBlockContext(st, position, entries, q.QueueInsertion)
		entry = entries[0]
		return nil
	})
	if err != nil {
		fail(w, err, 400)
		return
	}
	send(w, map[string]any{"track": picked, "entry": entry, "poolRef": folderPrefix + p.ID, "referenceOnly": q.ReferenceOnly})
}
