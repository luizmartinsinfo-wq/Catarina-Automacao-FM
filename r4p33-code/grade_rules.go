package main

import (
	"errors"
	"strings"
)

// Rules are independent of folder names; only the registered audio category
// determines whether it can be placed inside a musical/commercial block.
func gradeReferenceKind(st *State, ref string) string {
	switch ref {
	case "@MUSICA":
		return "music"
	case "@VINHETA":
		return "jingle"
	}
	if strings.HasPrefix(ref, folderPrefix) {
		if i := folderIndex(st, ref); i >= 0 {
			return st.AudioFolders[i].Kind
		}
	}
	for _, t := range st.Tracks {
		if t.ID == ref {
			return t.Kind
		}
	}
	return ""
}

func checkGradePlacement(st *State, blockKind, ref string) error {
	kind := gradeReferenceKind(st, ref)
	if blockKind == "musical" && kind == "commercial" && !st.Settings.AllowCommercialInMusic {
		return errors.New("regra da grade: comerciais não podem ser inseridos em blocos musicais. Altere em Ajustes > Regras da programação")
	}
	if blockKind == "commercial" && kind == "music" && !st.Settings.AllowMusicInCommercial {
		return errors.New("regra da grade: músicas não podem ser inseridas em blocos comerciais. Altere em Ajustes > Regras da programação")
	}
	return nil
}
