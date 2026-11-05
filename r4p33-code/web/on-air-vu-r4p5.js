'use strict';
// The top VU follows the physical ON-AIR endpoint, not every channel affected
// by the GERAL master. Native WASAPI sessions each report post-volume PCM RMS;
// combine only sessions actually routed to the same physical endpoint.
// Since this is not a hardware loopback capture, mixed-session RMS is an
// energy approximation; no audio samples are rerouted or duplicated here.
(function installOnAirMeter(){
 const recent=levels=>levels&&Number.isFinite(levels.at)&&performance.now()-levels.at<1100;
 const energy=levels=>({left:Math.max(0,Number(levels.left)||0),right:Math.max(0,Number(levels.right)||0)});
 window.catarinaOnAirNativeLevels=function(audioEngine){
  if(!audioEngine?.nativeOfficial)return null;
  const settings=typeof state==='undefined'?null:state?.settings;
  const onAir=settings?.wasapiOfficialDevice||'';
  const signals=[];
  if(recent(window.catarinaNativeOfficialLevels))signals.push(energy(window.catarinaNativeOfficialLevels));
  if(onAir&&window.catarinaNativeButtonsActive&&window.catarinaNativeButtonsDevice===onAir&&recent(window.catarinaNativeButtonsLevels)){
   signals.push(energy(window.catarinaNativeButtonsLevels));
  }
  if(onAir&&window.catarinaNativeAuxActive&&window.catarinaNativeAuxDevice===onAir&&recent(window.catarinaNativeAuxLevels)){
   signals.push(energy(window.catarinaNativeAuxLevels));
  }
  if(onAir&&window.catarinaNativeCueActive&&settings?.wasapiCueDevice===onAir&&recent(window.catarinaNativeCueLevels)){
   signals.push(energy(window.catarinaNativeCueLevels));
  }
  return {
   left:Math.sqrt(signals.reduce((total,s)=>total+s.left*s.left,0)),
   right:Math.sqrt(signals.reduce((total,s)=>total+s.right*s.right,0)),
   at:performance.now()
  };
 };
})();
