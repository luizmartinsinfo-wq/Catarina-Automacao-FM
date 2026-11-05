package main

import "testing"

func TestR4P20CartIconValidation(t *testing.T) {
	for _, icon := range []string{"", "music", "microphone", "megaphone", "clock", "headphones", "lightning", "vinyl", "wave", "jingle", "news", "radio", "broadcast", "podcast", "siren", "guitar", "piano", "cloud", "sun", "moon", "sparkle", "trophy", "repeat", "equalizer", "microphone2"} {
		if !validCartIcon(icon) {
			t.Errorf("ícone permitido %q foi recusado", icon)
		}
	}
	for _, icon := range []string{"custom.html", "<svg>", "UNKNOWN", "a/b"} {
		if validCartIcon(icon) {
			t.Errorf("ícone inválido %q foi aceito", icon)
		}
	}
	options := defaultCartOptions()
	options[2].Icon = "microphone"
	if err := validateCartOptions(options); err != nil {
		t.Fatalf("ícone salvo rejeitado: %v", err)
	}
	options[2].Icon = "invalido"
	if err := validateCartOptions(options); err == nil {
		t.Fatal("ícone inválido deveria ser rejeitado")
	}
}
