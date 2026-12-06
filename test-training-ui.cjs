const assert=require('node:assert/strict');
const vm=require('node:vm');
const {installComposureUi}=require('./src/composure-ui.cjs');
const {installQuickChatUi}=require('./src/quick-chat.cjs');
const player={id:9,name:'Test Bot',rlcAttributes:{values:Array(8).fill(80)}};
let playerCareer=false;
const globals={render(){},trainingHtml:()=>'<div>Native training</div>',trainingTileHtml:()=>'<div>Native tile</div>',
isPlayerMode:()=>playerCareer,BIG_LISTS:{training:{sub:()=>'<div>Native subtitle</div>'}},
topbarHtml:()=>'<button class="nav-tab" data-tab="agency" data-action="tab">Agency</button>',
tabInnerHtml:()=>'',tab:'agency',S:{saveId:1},C:()=>({teams:[],players:[player],userTeamId:2,currentDate:'2026-11-26'}),
teamById:()=>({playerIds:[9]}),playerById:()=>player,tl:x=>x,esc:x=>String(x),faceHtml:()=>'',document:{
documentElement:{lang:'en'},addEventListener(){},createElement:()=>({}),head:{append(){}}}};
vm.runInNewContext('('+installComposureUi.toString()+')()',globals);
const html=globals.trainingHtml();
assert.equal((html.match(/type="checkbox"/g)||[]).length,8);
assert.match(html,/rlc-drill-split/);
assert.match(html,/First touches/);
playerCareer=true;
assert.equal(globals.trainingHtml(),'<div>Native training</div>');
assert.equal(globals.trainingTileHtml(),'<div>Native tile</div>');
assert.equal(globals.BIG_LISTS.training.sub(),'<div>Native subtitle</div>');
vm.runInNewContext('('+installQuickChatUi.toString()+')([])',globals);
assert.match(globals.topbarHtml(),/Quick Chat<\/button>.*>Agency<\/button>/);
console.log('Manager training exercises, native Player Career training and Agency Quick Chat tab passed.');
