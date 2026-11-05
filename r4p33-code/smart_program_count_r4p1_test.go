package main

import (
	"encoding/json"
	"fmt"
	"testing"
)

func TestR4P1ProgramPromptCountVariable(t *testing.T) {
	for _, count := range []int{1, 2, 4, 6, 10, 30} {
		t.Run(fmt.Sprintf("%d_falas", count), func(t *testing.T) {
			a, _, owner := speechFixture(t)
			response := request(t, a, "POST", "/api/smart-program/starter", map[string]any{"program": "Programa livre", "count": count}, "", owner, true)
			if response.Code != 200 {
				t.Fatal(response.Body.String())
			}
			var result struct {
				Scripts []SmartScript `json:"scripts"`
			}
			if err := json.Unmarshal(response.Body.Bytes(), &result); err != nil || len(result.Scripts) != count {
				t.Fatalf("quantidade errada: %v, %d", err, len(result.Scripts))
			}
			codes := map[string]bool{}
			for i, s := range result.Scripts {
				if s.Position != i+1 || s.Program != "Programa livre" || s.Code == "" || codes[s.Code] {
					t.Fatalf("posição/código duplicado em %d: %+v", i, s)
				}
				codes[s.Code] = true
			}
			if count == 1 && result.Scripts[0].Name != "Locução única" {
				t.Fatalf("fala única precisa ser válida: %+v", result.Scripts[0])
			}
			if count > 1 && result.Scripts[count-1].Name != "Encerramento" {
				t.Fatalf("última posição deve ser encerramento: %+v", result.Scripts[count-1])
			}
			if count == 6 && result.Scripts[3].Name != "Próxima música" {
				t.Fatal("modelo padrão de 6 posições foi alterado")
			}
		})
	}
}

func TestR4P1RejectInvalidPromptCountWithoutPartialCreation(t *testing.T) {
	a, _, owner := speechFixture(t)
	before := len(a.store.state.SmartScripts)
	for _, count := range []int{-1, 101, 200} {
		r := request(t, a, "POST", "/api/smart-program/starter", map[string]any{"program": "Quantidade inválida", "count": count}, "", owner, true)
		if r.Code != 400 || len(a.store.state.SmartScripts) != before {
			t.Fatalf("quantidade %d aceita ou criou entradas parciais: %s", count, r.Body.String())
		}
	}
}
