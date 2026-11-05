package main

import (
	"errors"
	"fmt"
	"net/http"
	"strings"
	"unicode/utf8"
)

// A program is an ordered collection of independent prompts. They can be
// arranged between songs in a saved programming template, an hourly block,
// the live queue or a TXT schedule; their text is not produced until playout.
var programPromptStarters = []struct{ name, text string }{
	{"Abertura", "Crie uma abertura de rádio natural e animada para o programa {{programa}} da Catarina FM 87,9. Hoje é {{data}}. Dê as boas-vindas e convide o ouvinte a acompanhar o programa. Sem anunciar fatos que não foram fornecidos."},
	{"Previsão do tempo", "Apresente uma previsão objetiva, clara e natural no programa {{programa}}. Dados confirmados de São João do Sul: temperatura agora {{temperatura}}, condição {{condicao}}, mínima de hoje {{minima}} e máxima de {{maxima}}. Hoje é {{data}}. Use somente esses dados."},
	{"Músicas que tocaram", "Faça um desanúncio curto e descontraído para o programa {{programa}}. As últimas músicas confirmadas foram: {{ultimas_musicas}}. Não invente títulos nem artistas."},
	{"Próxima música", "Anuncie com entusiasmo a próxima música do programa {{programa}}: {{proxima_musica}}. Use apenas esse nome, sem inventar curiosidades ou datas."},
	{"Hora e curiosidade musical", "Faça uma intervenção breve e espontânea no programa {{programa}}. Hora atual: {{hora}}. Informação musical verificada (caso exista): {{curiosidade_musical}}. Se não houver curiosidade confirmada, não cite história nem ano de lançamento."},
	{"Encerramento", "Escreva uma despedida calorosa e original do programa {{programa}}, aqui na Catarina FM 87,9. Agradeça a audiência sem inventar nome de pessoas, notícias, horários ou fatos."},
}

// Retain the original six examples for existing workflows, while allowing
// shorter or longer programs. New positions remain editable independently.
func starterForProgramSlot(index, count int) (name, prompt string) {
	if count == 1 {
		return "Locução única", "Crie uma locução completa, natural e objetiva para o programa {{programa}} da Catarina FM 87,9. Hoje é {{data}}. Use somente informações fornecidas e não invente fatos."
	}
	if index == count-1 {
		end := programPromptStarters[len(programPromptStarters)-1]
		return end.name, end.text
	}
	if index < len(programPromptStarters)-1 {
		starter := programPromptStarters[index]
		return starter.name, starter.text
	}
	return fmt.Sprintf("Bloco %02d", index+1), "Crie uma intervenção original e natural para o programa {{programa}} da Catarina FM 87,9. Use apenas os dados disponíveis e deixe a fala pronta para ser personalizada conforme o assunto deste bloco."
}

func (a *App) smartProgramStarter(w http.ResponseWriter, r *http.Request) {
	if !a.requireLease(w, r) {
		return
	}
	var q struct {
		Program string `json:"program"`
		Count   int    `json:"count"`
	}
	if !decode(w, r, &q) {
		return
	}
	q.Program = strings.TrimSpace(q.Program)
	// Existing integrations that omit count continue to create six prompts.
	if q.Count == 0 {
		q.Count = len(programPromptStarters)
	}
	if q.Count < 1 || q.Count > 100 {
		fail(w, errors.New("informe uma quantidade de 1 a 100 prompts"), 400)
		return
	}
	if q.Program == "" || utf8.RuneCountInString(q.Program) > 100 || strings.ContainsAny(q.Program, "\r\n") {
		fail(w, errors.New("informe o nome do programa (até 100 caracteres)"), 400)
		return
	}
	var created []SmartScript
	err := a.store.update(func(st *State) error {
		if len(st.SmartScripts)+q.Count > 100 {
			return errors.New("limite de 100 prompts no acervo; reduza a quantidade")
		}
		for _, s := range st.SmartScripts {
			if strings.EqualFold(s.Program, q.Program) {
				return errors.New("já há prompts para este programa; edite a lista existente")
			}
		}
		for i := 0; i < q.Count; i++ {
			name, text := starterForProgramSlot(i, q.Count)
			code := nextAvailableCode(st, "S")
			s := SmartScript{ID: uid(), Program: q.Program, Position: i + 1, Name: name, Code: code, Mode: "prompt", Policy: "fresh", Text: text}
			if e := validateSmartScript(st, s); e != nil {
				return e
			}
			created = append(created, s)
			st.SmartScripts = append(st.SmartScripts, s)
		}
		return nil
	})
	if err != nil {
		fail(w, err, 400)
		return
	}
	send(w, map[string]any{"scripts": created})
}
