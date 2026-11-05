'use strict';
const test=require('node:test');
const assert=require('node:assert/strict');
const {calculate,durationEstimate}=require('./web/grade-forecast-r4p23.js');

const at='2026-11-04T10:00:00-03:00';
const when=s=>Date.parse('2026-11-04T'+s+'-03:00');
const tracks={a:{kind:'music',duration:180},b:{kind:'commercial',duration:30},c:{kind:'music',duration:240},x:{kind:'jingle'}};
const resolve=id=>tracks[id]||{kind:'missing'};
const length=t=>t.duration||0;
const plan=(at,trackIds,other={})=>({at,trackIds,...other});

test('Calcula horário individual e encadeia blocos musicais e comerciais',()=>{
 const rows=calculate([
  plan(at,['a','b']),
  plan('2026-11-04T10:02:00-03:00',['c'])
 ],resolve,length,when('09:58:00'));
 assert.equal(rows[0].rows[0].startMs,when('10:00:00'));
 assert.equal(rows[0].rows[1].startMs,when('10:03:00'));
 assert.equal(rows[1].rows[0].startMs,when('10:03:30'));
 assert.equal(rows[1].endMs,when('10:07:30'));
});

test('O próximo bloco de horário exato elimina atrasos e incertezas',()=>{
 const rows=calculate([
  plan(at,['a','@PAUSA','b']),
  plan('2026-11-04T10:04:00-03:00',['c'],{hardStart:true})
 ],resolve,length,when('10:00:00'));
 assert.equal(rows[0].rows[2].dependent,true);
 assert.equal(rows[1].rows[0].dependent,false);
 assert.equal(rows[1].rows[0].startMs,when('10:04:00'));
});

test('Arquivo ainda sem duração mantém previsão aproximada nos seguintes',()=>{
 const rows=calculate([plan(at,['x','a'])],resolve,length,when('09:59:00'));
 assert.equal(rows[0].rows[0].provisional,true);
 assert.equal(rows[0].rows[1].provisional,true);
 assert.equal(rows[0].rows[1].startMs,when('10:00:08'));
 assert.equal(durationEstimate('x',tracks.x,length).seconds,8);
});

test('Desativar preserva o cartão, mas não desloca a previsão dos outros blocos',()=>{
 const rows=calculate([
  plan(at,['a'],{disabled:true}),
  plan('2026-11-04T10:01:00-03:00',['b'])
 ],resolve,length,when('09:59:00'));
 assert.equal(rows[0].disabled,true);
 assert.equal(rows[0].rows[0].disabled,true);
 assert.equal(rows[1].rows[0].startMs,when('10:01:00'));
});

test('Itens descartados pelo limite não aumentam a duração prevista',()=>{
 const rows=calculate([plan(at,['a','c','b'],{playIndices:[0,2]})],resolve,length,when('09:59:00'));
 assert.equal(rows[0].rows[1].discarded,true);
 assert.equal(rows[0].rows[2].startMs,when('10:03:00'));
 assert.equal(rows[0].endMs,when('10:03:30'));
});

test('Previsão inicia após o áudio e os itens já presentes na fila atual',()=>{
 const rows=calculate([plan(at,['b'])],resolve,length,when('10:01:00'),when('10:06:00'));
 assert.equal(rows[0].rows[0].startMs,when('10:06:00'));
});
