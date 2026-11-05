package main

import (
	"testing"
	"time"
)

// The Qt shell must not keep the browser out when the operator explicitly
// requests the legacy interface. An unrelated window cannot steal its lease.
func TestNativeQtLeaseHandoff(t *testing.T) {
	a, _ := testApp(t)
	qtOwner := "qt-native-controller-123456"
	webOwner := "browser-controller-123456"
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": qtOwner}, "", "", true); r.Code != 200 {
		t.Fatalf("qt nao conseguiu controlar: %s", r.Body.String())
	}
	a.store.mu.Lock()
	leaseAt := a.store.leaseAt
	a.store.mu.Unlock()
	if r := request(t, a, "POST", "/api/lease/release", nil, "", webOwner, true); r.Code != 409 {
		t.Fatal("outra interface liberou o controle do Qt")
	}
	if r := request(t, a, "POST", "/api/lease/release", nil, "", qtOwner, false); r.Code != 401 {
		t.Fatal("solicitacao nao autenticada liberou o controle")
	}
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": webOwner}, "", "", true); r.Code != 409 {
		t.Fatal("browser assumiu controle antes do handoff")
	}
	if r := request(t, a, "POST", "/api/lease/release", nil, "", qtOwner, true); r.Code != 200 {
		t.Fatalf("handoff recusado: %s", r.Body.String())
	}
	a.store.mu.Lock()
	if a.store.lease != "" || !a.store.leaseAt.Equal(leaseAt) {
		a.store.mu.Unlock()
		t.Fatal("liberacao alterou o relogio de seguranca ou preservou o bloqueio")
	}
	a.store.mu.Unlock()
	if r := request(t, a, "POST", "/api/lease", map[string]string{"owner": webOwner}, "", "", true); r.Code != 200 {
		t.Fatalf("browser nao assumiu imediatamente: %s", r.Body.String())
	}
	a.store.mu.Lock()
	a.store.leaseAt = time.Now().Add(-20 * time.Second)
	a.store.mu.Unlock()
	if !shouldRunDetachedClock(a.store.leaseAt, time.Now(), true) {
		t.Fatal("transporte desanexado nao seria protegido depois da desconexao")
	}
}
