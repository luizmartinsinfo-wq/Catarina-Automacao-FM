package main

import (
	"errors"
	"fmt"
	"strings"
	"unicode"
)

// The weekly guide contains display metadata only. Audio execution remains
// exclusively controlled by the existing GRADE, MAPA and scheduled blocks.
func validateProgramGuide(guide []ProgramSlot) error {
	if len(guide) > 128 {
		return errors.New("a grade de programas excede 128 horários")
	}
	ids := map[string]bool{}
	occupied := map[string]bool{}
	for _, slot := range guide {
		name := strings.TrimSpace(slot.Name)
		if len(slot.ID) < 1 || len(slot.ID) > 90 || ids[slot.ID] || name == "" || len([]rune(name)) > 120 {
			return errors.New("nome ou identificador inválido na grade de programas")
		}
		ids[slot.ID] = true
		for _, ch := range name {
			if unicode.IsControl(ch) {
				return errors.New("nome de programa contém caractere inválido")
			}
		}
		if len(slot.At) != 5 || slot.At[2] != ':' || slot.At[0] < '0' || slot.At[0] > '2' || slot.At[1] < '0' || slot.At[1] > '9' || slot.At[3] < '0' || slot.At[3] > '5' || slot.At[4] < '0' || slot.At[4] > '9' || slot.At[:2] > "23" || len(slot.Days) == 0 || len(slot.Days) > 7 {
			return fmt.Errorf("horário ou dias inválidos para %s", name)
		}
		seenDays := map[int]bool{}
		for _, day := range slot.Days {
			if day < 0 || day > 6 || seenDays[day] {
				return fmt.Errorf("dias inválidos para %s", name)
			}
			seenDays[day] = true
			key := fmt.Sprintf("%d/%s", day, slot.At)
			if occupied[key] && slot.Enabled {
				return fmt.Errorf("2 programas ativos no mesmo horário: %s", key)
			}
			if slot.Enabled {
				occupied[key] = true
			}
		}
	}
	return nil
}
