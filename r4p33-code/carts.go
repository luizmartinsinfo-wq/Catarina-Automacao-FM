package main

import (
	"errors"
	"fmt"
	"net/http"
	"regexp"
	"strings"
	"unicode"
)

type CartOption struct {
	Shortcut     string `json:"shortcut"`
	Loop         bool   `json:"loop"`
	Label        string `json:"label,omitempty"`
	Color        string `json:"color,omitempty"`
	Icon         string `json:"icon,omitempty"`
	Next         string `json:"next,omitempty"`
	OutputDevice string `json:"outputDevice,omitempty"`
}

func defaultCartOptions() []CartOption {
	options := make([]CartOption, 12)
	for i := range options {
		options[i].Shortcut = fmt.Sprintf("F%d", i+1)
	}
	return options
}

func validateCartTabNames(names []string) error {
	if len(names) != 2 { return errors.New("as duas abas de botões precisam de nome") }
	for _, name := range names {
		if name == "" || strings.TrimSpace(name) != name || len([]rune(name)) > 24 || strings.IndexFunc(name, unicode.IsControl) >= 0 {
			return errors.New("nome da aba inválido: use de 1 a 24 caracteres")
		}
	}
	return nil
}

var cartKeyPattern = regexp.MustCompile(`^(F([1-9]|1[0-2])|[A-Z0-9]|NUM[0-9]|SPACE)$`)
var cartColorPattern = regexp.MustCompile(`^#[0-9a-fA-F]{6}$`)

func validCartIcon(icon string) bool {
	switch icon {
	case "", "music", "microphone", "microphone2", "megaphone", "clock", "headphones", "lightning", "vinyl", "wave", "jingle", "news",
		"radio", "broadcast", "bell", "phone", "siren", "speaker", "guitar", "piano", "drum", "cloud", "sun", "moon",
		"star", "heart", "smile", "calendar", "play", "repeat", "sparkle", "podcast", "timer", "film", "folder", "alert",
		"flag", "trophy", "volume", "equalizer", "zap":
		return true
	}
	return false
}

func validCartNext(next string) bool {
	switch next {
	case "", "left", "right", "up", "down", "program":
		return true
	}
	return false
}

func normalizedCartShortcut(value string) (string, error) {
	value = strings.ToUpper(strings.ReplaceAll(strings.TrimSpace(value), " ", ""))
	if value == "" {
		return "", nil
	}
	parts := strings.Split(value, "+")
	if len(parts) > 4 {
		return "", errors.New("atalho inválido: use uma tecla com Ctrl, Alt ou Shift opcionais")
	}
	modifiers := map[string]bool{}
	for _, part := range parts[:len(parts)-1] {
		if (part != "CTRL" && part != "ALT" && part != "SHIFT") || modifiers[part] {
			return "", errors.New("combinação de atalho inválida")
		}
		modifiers[part] = true
	}
	key := parts[len(parts)-1]
	if !cartKeyPattern.MatchString(key) {
		return "", errors.New("use F1 a F12, letra, número, NUM0 a NUM9 ou SPACE; pode combinar Ctrl, Alt e Shift")
	}
	canonical := ""
	for _, mod := range []string{"Ctrl", "Alt", "Shift"} {
		if modifiers[strings.ToUpper(mod)] {
			canonical += mod + "+"
		}
	}
	canonical += key
	// Keep common window/session commands available to the browser and Windows.
	switch canonical {
	case "Alt+F4", "Ctrl+W", "Ctrl+Shift+W", "Ctrl+R", "Ctrl+Shift+R", "Ctrl+T", "Ctrl+N", "Ctrl+Shift+N", "Ctrl+L":
		return "", errors.New("essa combinação é reservada para o navegador ou Windows; escolha outro atalho")
	}
	return canonical, nil
}

func validateCartOptions(options []CartOption) error {
	if len(options) != 12 {
		return errors.New("configuração dos 12 botões incompleta")
	}
	seen := map[string]int{}
	for i, option := range options {
		if strings.TrimSpace(option.Label) != option.Label || len([]rune(option.Label)) > 48 || strings.IndexFunc(option.Label, unicode.IsControl) >= 0 {
			return fmt.Errorf("nome de exibição inválido no botão %d", i+1)
		}
		if option.Color != "" && !cartColorPattern.MatchString(option.Color) {
			return fmt.Errorf("cor inválida no botão %d", i+1)
		}
		if !validCartIcon(option.Icon) {
			return fmt.Errorf("ícone inválido no botão %d", i+1)
		}
		if !validCartNext(option.Next) {
			return fmt.Errorf("ação ao terminar inválida no botão %d", i+1)
		}
		if option.Loop && option.Next != "" {
			return fmt.Errorf("botão %d: LOOP e avanço automático não podem estar ligados juntos", i+1)
		}
		if len(option.OutputDevice) > 512 || strings.IndexFunc(option.OutputDevice, unicode.IsControl) >= 0 {
			return fmt.Errorf("dispositivo de saída inválido no botão %d", i+1)
		}
		shortcut, err := normalizedCartShortcut(option.Shortcut)
		if err != nil || shortcut != option.Shortcut {
			return fmt.Errorf("atalho inválido no botão %d", i+1)
		}
		if shortcut == "" {
			continue
		}
		if other, ok := seen[shortcut]; ok {
			return fmt.Errorf("o atalho %s já está no botão %d; escolha outro ou remova o anterior", shortcut, other+1)
		}
		seen[shortcut] = i
	}
	return nil
}

func (a *App) carts(w http.ResponseWriter, r *http.Request) {
	var q struct {
		Bank         int     `json:"bank"`
		TabName      *string `json:"tabName"`
		Index        *int    `json:"index"`
		TrackID      *string `json:"trackId"`
		Shortcut     *string `json:"shortcut"`
		Loop         *bool   `json:"loop"`
		Label        *string `json:"label"`
		Color        *string `json:"color"`
		Icon         *string `json:"icon"`
		Next         *string `json:"next"`
		OutputDevice *string `json:"outputDevice"`
	}
	if !decode(w, r, &q) {
		return
	}
	done(w, a.store.update(func(st *State) error {
		if q.Bank < 0 || q.Bank > 1 { return errors.New("aba de botões inválida") }
		if q.TabName != nil {
			st.CartTabNames[q.Bank] = strings.TrimSpace(*q.TabName)
			if err := validateCartTabNames(st.CartTabNames); err != nil { return err }
		}
		// Renaming a tab does not require changing an audio assignment.
		if q.Index == nil { if q.TabName != nil { return nil }; return errors.New("botão inválido") }
		if *q.Index < 0 || *q.Index >= 12 {
			return errors.New("botão inválido")
		}
		index := *q.Index
		cartIDs,cartOptions := st.Carts,st.CartOptions
		if q.Bank == 1 { cartIDs,cartOptions = st.Carts2,st.CartOptions2 }
		if q.TrackID != nil {
			if *q.TrackID != "" {
				if _, ok := a.store.trackLocked(*q.TrackID); !ok {
					return errors.New("áudio não encontrado")
				}
			}
			cartIDs[index] = *q.TrackID
		}
		if q.Shortcut != nil {
			value, err := normalizedCartShortcut(*q.Shortcut)
			if err != nil {
				return err
			}
			cartOptions[index].Shortcut = value
		}
		if q.Loop != nil {
			cartOptions[index].Loop = *q.Loop
		}
		if q.Label != nil {
			cartOptions[index].Label = strings.TrimSpace(*q.Label)
		}
		if q.Color != nil {
			cartOptions[index].Color = *q.Color
		}
		if q.Icon != nil {
			cartOptions[index].Icon = *q.Icon
		}
		if q.Next != nil {
			cartOptions[index].Next = *q.Next
		}
		if q.OutputDevice != nil {
			cartOptions[index].OutputDevice = *q.OutputDevice
		}
		if err := validateCartOptions(cartOptions); err != nil {
			return err
		}
		return shortcutCartCollision(st.Settings.Shortcuts, cartOptions)
	}))
}
