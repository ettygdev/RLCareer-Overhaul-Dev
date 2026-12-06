'use strict';

const assert = require('node:assert/strict');
const { installCareerExtras } = require('./src/career-extras.cjs');
const { installCoaches } = require('./src/coaches.cjs');
const { installComposure } = require('./src/composure.cjs');
const { installRecruitment, recruitmentRules } = require('./src/recruitment.cjs');
const { installSetupGear, setupGearCatalog } = require('./src/setup-gear.cjs');

const user = { id: 1, name: 'User', isUser: true, teamId: 1, rating: 78, age: 20 };
const opponent = { id: 2, name: 'Rival', teamId: 2, rating: 76, age: 19 };
const club = { id: 1, name: 'Home', playerIds: [1], budget: 100000, regionId: 'eu' };
const other = { id: 2, name: 'Away', playerIds: [2], budget: 90000, regionId: 'eu' };
const state = { mode: 'player', userPlayerId: 1, userTeamId: 1, currentDate: '2026-11-30',
  players: [user, opponent], teams: [club, other], inbox: [], nextId: 25 };
const engine = {
  isPlayerCareer: s => s.mode === 'player',
  teamById: (s, id) => s.teams.find(team => team.id === id),
  playerById: (s, id) => s.players.find(player => player.id === id),
  playerView: (_s,p) => ({ rating: p.rating }),
  transferWindow: () => ({ open: true }),
  addDays: (date, n) => new Date(Date.parse(date) + n * 86400000).toISOString().slice(0,10),
  advance(s, date) { s.currentDate = date; return { stopped: 'day' }; },
  facilityBoard: () => ({}), sideLineup: () => [], talkBoostFor: () => 0,
  setDayNote: () => ({ok:true}), migrateState() {}, applyUserResult() {},
};
const coachProfiles = { assignments: [], profiles: [
  { id: 'alpha', name: 'Alpha', fee: 1000, mental: 85, training: 5 },
  { id: 'bravo', name: 'Bravo', fee: 1000, mental: 75, training: 5 },
] };
const staff = installCoaches(engine,coachProfiles);
installComposure(engine,{},staff);
installCareerExtras(engine);
installRecruitment(engine,recruitmentRules,require('./src/player-attributes.json'));
installSetupGear(engine,setupGearCatalog());
engine.migrateState(state);
engine.advance(state,'2026-12-01');
assert.equal(club.rlcMentalCoach.id,'alpha');
assert.equal(other.rlcMentalCoach.id,'bravo');
assert.ok(club.rlcLoadouts[1]);
assert.ok(other.rlcLoadouts[2]);
assert.equal(club.rlcComposureSession.players[0],1);
assert.equal(other.rlcComposureSession.players[0],2);
assert.equal(club.rlcScoutingJob.playerId,2);
assert.deepEqual(state.inbox.map(mail=>mail.type),
  ['rlc_club_coach','rlc_club_composure','rlc_club_equipment']);
assert.ok(state.inbox.every(mail=>mail.unread && mail.date==='2026-12-01'));
assert.equal(engine.setDayNote(state,'rlc-composure/v1','train:1').ok,false);
const previous = user.rlcComposure.growth;
engine.advance(state,'2026-12-03');
assert.ok(user.rlcComposure.growth>previous);
assert.ok(opponent.rlcComposure.growth>0);
const trained = user.rlcComposure.growth;
engine.advance(state,'2026-12-03');
assert.equal(user.rlcComposure.growth,trained);
engine.advance(state,'2026-12-11');
assert.equal(club.rlcScoutingReports[0].playerId,2);
assert.ok(club.rlcScoutingReports[0].rlc.skills);
assert.equal(state.inbox.filter(mail=>mail.type==='rlc_club_scouting').length,1);
assert.equal(state.inbox.filter(mail=>mail.type==='rlc_club_equipment').length,1);
