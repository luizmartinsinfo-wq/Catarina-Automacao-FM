package main

import (
	"os"
	"path/filepath"
	"slices"
	"strings"
	"testing"
	"time"
)

func TestR4P36OperatorGradeSurvivesRestartWithoutChangingTXT(t *testing.T) {
	a, tracks := testApp(t)
	when := time.Now().In(time.Local).Add(3 * time.Hour).Truncate(time.Minute)
	dir := t.TempDir()
	file := filepath.Join(dir, when.Format("02-01-2006")+".txt")
	original := when.Format("15:04")+" "+tracks[0].Code+", "+tracks[1].Code+"\n"
	if err := os.WriteFile(file, []byte(original), 0600); err != nil { t.Fatal(err) }
	if err := a.store.update(func(st *State) error {
		st.Settings.TextPlanPath, st.Settings.TextPlanEnabled = dir, true
		return nil
	}); err != nil { t.Fatal(err) }
	owner := "r4p36-save-and-reopen"
	if r := request(t, a, "POST", "/api/lease", map[string]any{"owner":owner}, "", "", true); r.Code != 200 { t.Fatal(r.Body.String()) }
	var block PlanWindowBlock
	for _, b := range a.store.planWindow(time.Now(), 24).Blocks { if b.Source=="GRADE" && b.At==when.Format(time.RFC3339) { block=b; break } }
	if block.Source=="" { t.Fatal("future block missing") }
	newCodes:=[]string{tracks[1].Code,tracks[0].Code}
	q:=map[string]any{"source":"GRADE","at":block.At,"revision":block.Revision,"liveRevision":block.LiveRevision,
		"codes":newCodes,"chosenTrackIds":[]string{"",""}}
	if r:=request(t,a,"POST","/api/plan-block/live-edit",q,"",owner,true);r.Code!=200 {t.Fatal(r.Code,r.Body.String())}
	journal:=filepath.Join(a.store.dir,operatorGradeFile)
	if bytes,err:=os.ReadFile(journal);err!=nil||!strings.Contains(string(bytes),tracks[1].Code){t.Fatal("local journal not saved",err)}
	if bytes,err:=os.ReadFile(file);err!=nil||string(bytes)!=original{t.Fatal("official TXT changed",err)}
	reloaded,err:=openStore(a.store.dir)
	if err!=nil {t.Fatal("restarting with saved journal",err)}
	for _,b:=range reloaded.planWindow(time.Now(),24).Blocks {
		if b.Source=="GRADE"&&b.At==block.At {
			if !b.Temporary||b.Conflict||!slices.Equal(b.Codes,newCodes)||!slices.Equal(b.TrackIDs,[]string{tracks[1].ID,tracks[0].ID}) {
				t.Fatalf("saved order not recovered on restart: %+v",b)
			}
			return
		}
	}
	t.Fatal("block missing after restart")
}

func TestR4P36MakerUpdatesOtherBlockAndOffersExplicitConflictChoice(t *testing.T) {
	a,tracks:=testApp(t)
	when:=time.Now().In(time.Local).Add(3*time.Hour).Truncate(time.Minute)
	other:=when.Add(5*time.Minute)
	dir:=t.TempDir()
	file:=filepath.Join(dir,when.Format("02-01-2006")+".txt")
	start:=when.Format("15:04")+" "+tracks[0].Code+", "+tracks[1].Code+"\n"
	otherLine:=other.Format("15:04")+" "+tracks[2].Code+"\n"
	if err:=os.WriteFile(file,[]byte(start+otherLine),0600);err!=nil{t.Fatal(err)}
	if err:=a.store.update(func(st *State)error{st.Settings.TextPlanPath,st.Settings.TextPlanEnabled=dir,true;return nil});err!=nil{t.Fatal(err)}
	owner:="r4p36-maker-conflict"
	if r:=request(t,a,"POST","/api/lease",map[string]any{"owner":owner},"","",true);r.Code!=200{t.Fatal(r.Body.String())}
	find:=func()PlanWindowBlock{
		t.Helper()
		for _,b:=range a.store.planWindow(time.Now(),24).Blocks{if b.Source=="GRADE"&&b.At==when.Format(time.RFC3339){return b}}
		t.Fatal("future grade missing");return PlanWindowBlock{}
	}
	before:=find()
	newCodes:=[]string{tracks[1].Code,tracks[0].Code}
	q:=map[string]any{"source":"GRADE","at":before.At,"revision":before.Revision,"liveRevision":before.LiveRevision,
		"codes":newCodes,"chosenTrackIds":[]string{"",""}}
	if r:=request(t,a,"POST","/api/plan-block/live-edit",q,"",owner,true);r.Code!=200{t.Fatal(r.Body.String())}
	// A Maker change to another clock hour does not discard this edit.
	if err:=os.WriteFile(file,[]byte(start+other.Format("15:04")+" "+tracks[0].Code+"\n"),0600);err!=nil{t.Fatal(err)}
	unchanged:=find()
	if !unchanged.Temporary||unchanged.Conflict||!slices.Equal(unchanged.Codes,newCodes){t.Fatalf("unrelated Maker edit discarded local block: %+v",unchanged)}
	// Editing this SAME hour suspends the local override until the operator chooses.
	maker:=when.Format("15:04")+" "+tracks[2].Code+"\n"+otherLine
	if err:=os.WriteFile(file,[]byte(maker),0600);err!=nil{t.Fatal(err)}
	conflict:=find()
	if !conflict.Conflict||conflict.Temporary||!slices.Equal(conflict.Codes,[]string{tracks[2].Code}) {
		t.Fatalf("conflict must display the updated official block: %+v",conflict)
	}
	q["revision"],q["liveRevision"] = conflict.Revision,conflict.LiveRevision
	if r:=request(t,a,"POST","/api/plan-block/live-edit",q,"",owner,true);r.Code!=409{t.Fatal("silent overwrite of Maker conflict",r.Code)}
	keep:=map[string]any{"action":"keep-live","source":"GRADE","at":conflict.At,"revision":conflict.Revision,"liveRevision":conflict.LiveRevision}
	if r:=request(t,a,"POST","/api/plan-block/live-edit",keep,"",owner,true);r.Code!=200{t.Fatal("keep operator grade",r.Code,r.Body.String())}
	retained:=find()
	if !retained.Temporary||retained.Conflict||!slices.Equal(retained.Codes,newCodes){t.Fatalf("operator choice not applied: %+v",retained)}
	if bytes,err:=os.ReadFile(file);err!=nil||string(bytes)!=maker{t.Fatal("keep choice modified Maker TXT",err)}
	// A later Maker change prompts again, this time use the official revision.
	newMaker:=when.Format("15:04")+" "+tracks[0].Code+"\n"+otherLine
	if err:=os.WriteFile(file,[]byte(newMaker),0600);err!=nil{t.Fatal(err)}
	conflict=find()
	if !conflict.Conflict{t.Fatal("second conflict not visible")}
	useGrade:=map[string]any{"action":"use-grade","source":"GRADE","at":conflict.At,"revision":conflict.Revision,"liveRevision":conflict.LiveRevision}
	if r:=request(t,a,"POST","/api/plan-block/live-edit",useGrade,"",owner,true);r.Code!=200{t.Fatal("use official grade",r.Code,r.Body.String())}
	final:=find()
	if final.Conflict||final.Temporary||!slices.Equal(final.Codes,[]string{tracks[0].Code}){t.Fatalf("Maker choice not applied: %+v",final)}
	if bytes,err:=os.ReadFile(file);err!=nil||string(bytes)!=newMaker{t.Fatal("choice modified TXT",err)}
}
