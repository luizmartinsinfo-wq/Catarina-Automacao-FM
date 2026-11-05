package main

import "strings"

// TXT files can be prepared before their audio is registered. These references
// remain visible in the queue and never point to an arbitrary filesystem path.
const pendingPrefix = "@PENDENTE:"
const emptySlotPrefix = "@VAZIO:"

func isTXTPlaceholder(ref string) bool {
	return strings.HasPrefix(ref, pendingPrefix) || strings.HasPrefix(ref, emptySlotPrefix)
}

func pendingCode(ref string) string {
	return strings.TrimPrefix(ref, pendingPrefix)
}

func placeholderTrack(ref string) Track {
	if strings.HasPrefix(ref, emptySlotPrefix) {
		at := strings.TrimPrefix(ref, emptySlotPrefix)
		return Track{ID: ref, Code: "VAZIO", Title: "BLOCO VAZIO · " + at + " · aguardando programação", Kind: "missing"}
	}
	code := pendingCode(ref)
	return Track{ID: ref, Code: code, Title: "ARQUIVO NÃO ENCONTRADO · " + code, Kind: "missing", Artist: "Código ainda não cadastrado"}
}

// Resolve the code on demand. This also supports commands and folder codes
// registered after the TXT schedule was already inserted into the queue.
func referenceForTXTCode(st *State, code string) string {
	code = normalizedCode(code)
	for _, group := range st.CommercialGroups {
		if group.Code == code {
			return commercialGroupPrefix + group.ID
		}
	}
	if reservedCode(code) {
		return "@" + code
	}
	for _, t := range planTracks(st) {
		if normalizedCode(t.Code) == code {
			return t.ID
		}
	}
	for _, t := range st.Tracks {
		if t.Kind == "commercial" && t.LegacyCode != "" && normalizedCode(t.LegacyCode) == code {
			return t.ID
		}
	}
	if code == "VHT" {
		return "@VINHETA"
	}
	return ""
}
