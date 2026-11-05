'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

test('somente locuções geradas recebem recuperação especial de falha', () => {
 const source = fs.readFileSync('web/audio-playback.js', 'utf8');
 const check = vm.runInNewContext(source + '\n({isGeneratedSpeechEntry,shouldRetryPlaybackFailure})');
 assert.equal(check.isGeneratedSpeechEntry({trackId:'@SMART:drop'}),true);
 assert.equal(check.isGeneratedSpeechEntry({trackId:'@TTS:boletim'}),true);
 for(const ref of ['@PAUSA','@REFRAO','@VINHETA','123','']){
  assert.equal(check.isGeneratedSpeechEntry({trackId:ref}),false,ref);
 }
 assert.equal(check.isGeneratedSpeechEntry(null),false);
 assert.equal(check.shouldRetryPlaybackFailure(0,true),true);
 assert.equal(check.shouldRetryPlaybackFailure(8,true),false);
 assert.equal(check.shouldRetryPlaybackFailure(0,false),false);
});

test('tanto falha ao carregar quanto erro durante reprodução ignoram TTS no limite de falhas consecutivas', () => {
 const source = fs.readFileSync('web/app.js','utf8');
 const matches=source.match(/if\(!isGeneratedSpeechEntry\(d\.entry\)\)this\.failureCount\+\+/g)||[];
 assert.equal(matches.length,2,'ambos caminhos de falha devem ignorar voz gerada');
 assert.match(source,/if\(shouldRetryPlaybackFailure\(this\.failureCount,this\.automatic\)\)/);
});
