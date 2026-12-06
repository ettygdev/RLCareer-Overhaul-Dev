'use strict';

function careerRankedRules(imports = []) {
  // Observed entry floors, in 1v1, 2v2, 3v3 order. https://omnistats.org/mmr-chart
  const floors = [
    [-100,145,215,275,335,395,455,515,575,635,695,755,815,875,934,994,1048,1107,1166,1226,1288,1341],
    [-100,169,232,291,352,411,472,533,593,653,712,772,835,914,994,1075,1195,1314,1435,1575,1715,1860],
    [-100,175,235,295,355,415,475,535,595,655,715,775,835,915,995,1075,1195,1315,1435,1575,1712,1862]
  ];
  const doublesDivisions = [
    [119,138,157],[179,198,217],[239,258,277],[299,318,337],[359,378,397],[419,438,457],
    [479,498,517],[539,558,577],[599,618,637],[659,678,697],[719,738,757],[779,798,817],
    [844,868,892],[924,948,972],[1004,1028,1052],[1095,1128,1162],[1214,1248,1282],
    [1335,1368,1402],[1462,1498,1537],[1601,1638,1677],[1744,1788,1832]
  ];
  const starts = floors.map(playlist => playlist[20]);
  const doublesReference = { zen:2684, rw9:2775, dralii:2736, nass:2679, reisplasma:2083 };
  const names = ['Bronze','Silver','Gold','Platinum','Diamond','Champion','Grand Champion'];
  const roman = ['I','II','III'];
  const titles = names.flatMap(name => roman.map(level => name + ' ' + level)).concat('Supersonic Legend');
  const validMode = mode => Number.isInteger(mode) && mode >= 1 && mode <= starts.length;
  const validMmr = value => Number.isSafeInteger(value) && value >= 0 && value <= 4000;
  const datePattern = /^\d{4}-\d{2}-\d{2}$/;
  const official = new Map();
  for (const row of Array.isArray(imports) ? imports : []) {
    if (!row || !Number.isSafeInteger(row.playerId) || typeof row.name !== 'string' ||
        !datePattern.test(row.observedOn) || !/^https:\/\//.test(row.source) || !row.mmr) continue;
    const saved = official.get(row.playerId);
    if (!saved || saved.observedOn < row.observedOn) official.set(row.playerId, row);
  }

  function rankDetails(mmr, mode) {
    const thresholds = floors[mode - 1];
    const index = Math.max(0,thresholds.findLastIndex(threshold => mmr >= threshold));
    const from = thresholds[index];
    const until = thresholds[index+1];
    if (until == null) return { title:titles[index], division:null };
    const divisions = mode === 2 ? doublesDivisions[index] : doublesDivisions[index].map(value =>
      Math.round(from + (until - from) * (value - floors[1][index]) / (floors[1][index + 1] - floors[1][index])));
    return { title:titles[index], division:1 + divisions.filter(threshold => mmr >= threshold).length };
  }

  function seed(player, mode) {
    const row = official.get(player.id);
    const observed = row?.mmr?.[`${mode}v${mode}`];
    if (player.real && row?.name === player.name && validMmr(observed))
      return { mmr:observed, source:'observed', observedOn:row.observedOn };
    const reference = player.real && mode === 2 ? doublesReference[String(player.name).toLowerCase()] : undefined;
    if (Number.isInteger(reference)) return { mmr:reference, source:'estimated' };
    const start = starts[mode - 1];
    const overall = Number.isFinite(player.rating) ? player.rating : 70;
    const strength = Math.min(1,Math.max(0,(overall - 68) / 30));
    const elite = [1800,2750,2200][mode-1];
    const mmr = Math.round(start - 42 + (elite - start + 42) * strength ** 1.65);
    return { mmr, source:'estimated' };
  }

  function oldEstimate(player, mode) {
    const overall = Number.isFinite(player.rating) ? player.rating : 70;
    return Math.max(100,Math.round([1320,1700,1690][mode-1] + (overall-86)*[31,37,36][mode-1]));
  }

  function previousSeed(player, mode) {
    const overall = Number.isFinite(player.rating) ? player.rating : 70;
    const strength = Math.min(1, Math.max(0, (overall - 68) / 30));
    const start = [1320,1700,1690][mode-1];
    if (player.real && String(player.name).toLowerCase() === 'zen') return [1900,2500,2500][mode-1];
    return Math.round(start - 42 + ([1930,2570,2550][mode-1] - start + 42) * strength ** 1.65);
  }

  function rating(state, player, mode) {
    const imported = player.id === state.userPlayerId ? { mmr:starts[mode-1],source:'career' } : seed(player,mode);
    const data = state.rlcRanked;
    const saved = data?.players?.[player.id]?.[mode];
    if (!validMmr(saved)) return imported;
    if (data.model !== 3 && player.id !== state.userPlayerId && imported.source === 'estimated') {
      const baseline = data.model === 2 ? previousSeed(player,mode) : oldEstimate(player,mode);
      return { mmr:Math.max(0,Math.min(4000,imported.mmr + saved - baseline)),source:'career' };
    }
    return { mmr:saved, source:'career' };
  }

  function peak(state, player, mode) {
    const current = rating(state,player,mode).mmr;
    const saved = state.rlcRanked?.peaks?.[player.id]?.[mode] ?? 0;
    const history = player.id === state.userPlayerId
      ? (state.rlcRanked?.history || []).filter(match => match.mode === mode).map(match => match.mmr) : [];
    return Math.max(current,saved,...history);
  }

  function upgrade(state) {
    const data = state?.rlcRanked;
    if (!data || data.model === 3) return;
    for (const player of state.players || []) {
      const current = data.players?.[player.id];
      if (!current) continue;
      for (const mode of [1,2,3]) if (validMmr(current[mode])) current[mode] = rating(state,player,mode).mmr;
    }
    data.model = 3;
    data.peaks ??= {};
  }

  function candidates(state, mode, includeUser = false) {
    return (state.players || []).filter(player => !player.retired && (includeUser || player.id !== state.userPlayerId))
      .map(player => ({ id:player.id, name:player.name, ...rating(state, player, mode) }));
  }

  function leaderboard(state, mode) {
    return candidates(state, mode, true).sort((a,b) => b.mmr-a.mmr || a.name.localeCompare(b.name) || a.id-b.id);
  }

  function skill(team, mode) {
    const mean = team.reduce((total, entry) => total + entry.mmr, 0) / team.length;
    const highest = Math.max(...team.map(entry => entry.mmr));
    const weight = highest >= starts[mode-1] - 580 ? .65 : .35;
    return mean + (highest - mean) * weight;
  }

  function findMatch(state, mode, random = Math.random) {
    const human = state.players.find(player => player.id === state.userPlayerId && !player.retired);
    if (!human) return null;
    const user = { id:human.id, name:human.name, ...rating(state, human, mode) };
    const needed = mode * 2 - 1;
    const pool = candidates(state, mode).sort((a,b) => Math.abs(a.mmr-user.mmr)-Math.abs(b.mmr-user.mmr));
    if (pool.length < needed) return null;
    const distance = Math.max(75, Math.abs(pool[needed - 1].mmr - user.mmr));
    const shortlist = pool.filter(entry => Math.abs(entry.mmr - user.mmr) <= distance).slice(0, 32);
    let match, cost = Infinity;
    for (let trial = 0; trial < 24; trial++) {
      const remaining = shortlist.slice();
      const seats = Array.from({ length:needed }, () => remaining.splice(Math.floor(random() * remaining.length), 1)[0]);
      const home = [user,...seats.slice(0, mode - 1)];
      const away = seats.slice(mode - 1);
      const balance = Math.abs(skill(home,mode)-skill(away,mode)) +
        (Math.abs(skill(home,mode)-user.mmr)+Math.abs(skill(away,mode)-user.mmr))*.2;
      if (balance < cost) { match = { home, away }; cost = balance; }
    }
    return match;
  }

  function adjustment(player, own, rival, mode, won) {
    const expected = 1 / (1 + 10 ** ((skill(rival,mode) - (.55*skill(own,mode)+.45*player.mmr)) / 400));
    return Math.sign(Number(won) - expected) * Math.max(1, Math.round(Math.abs(Number(won) - expected) * 18));
  }

  function randomFrom(text) {
    let seed = 2166136261;
    for (const char of text) seed = Math.imul(seed ^ char.charCodeAt(0), 16777619);
    return () => {
      seed += 0x6d2b79f5;
      let value = Math.imul(seed ^ (seed >>> 15), seed | 1);
      value ^= value + Math.imul(value ^ (value >>> 7), value | 61);
      return ((value ^ (value >>> 14)) >>> 0) / 4294967296;
    };
  }

  function activity(player) {
    const random = randomFrom('activity:' + player.id + ':' + player.name);
    const pace = .3 + random() * .75;
    const weights = [0.18,0.78,0.41].map(base => base * pace * (.25 + random() * 1.65));
    if (random() < .32) weights[Math.floor(random() * 3)] *= .04;
    return weights;
  }

  function simulateDay(state, date) {
    if (!Array.isArray(state.players) || !datePattern.test(date)) return;
    const data = state.rlcRanked ??= initialState();
    if (data.simulatedThrough && data.simulatedThrough >= date) return;
    upgrade(state);
    const actors = state.players.filter(player => !player.retired && player.id !== state.userPlayerId)
      .map(player => ({ player, weights:activity(player) }));
    const counts = data.simulated ??= {};
    for (const mode of [1,2,3]) {
      const random = randomFrom('ranked:' + date + ':' + state.userPlayerId + ':' + mode);
      const pool = actors.filter(entry => random() < Math.min(.95,entry.weights[mode-1]))
        .map(({player}) => {
          const mmr = rating(state,player,mode).mmr;
          return { id:player.id, mmr, ability:seed(player,mode).mmr, sort:mmr+random()*75 };
        });
      const seats = mode*2;
      for (let round=0; round<3 && pool.length>=seats; round++) {
        pool.sort((a,b) => a.sort-b.sort);
        for (let index=0; index+seats<=pool.length; index+=seats) {
          const group = pool.slice(index,index+seats).sort((a,b) => b.mmr-a.mmr);
          const blue = [], orange = [];
          for (const [seat,player] of group.entries()) {
            (seat%4===0 || seat%4===3 ? blue : orange).push(player);
          }
          const blueAbility = skill(blue.map(player => ({mmr:player.ability})),mode);
          const orangeAbility = skill(orange.map(player => ({mmr:player.ability})),mode);
          const blueWon = random() < 1 / (1 + 10 ** ((orangeAbility-blueAbility)/400));
          const updates = [[blue,orange,blueWon],[orange,blue,!blueWon]].flatMap(([team,opponent,won]) =>
            team.map(player => ({ player, won, mmr:Math.max(0,Math.min(4000,
              player.mmr + adjustment(player,team,opponent,mode,won))) })));
          for (const { player, won, mmr } of updates) {
            const ratings = data.players[player.id] ??= {};
            const peaks = (data.peaks ??= {})[player.id] ??= {};
            const track = counts[player.id] ??= {};
            const record = track[mode] ??= { wins:0,losses:0 };
            peaks[mode] = Math.max(peaks[mode] || 0, player.mmr, mmr);
            ratings[mode] = player.mmr = mmr;
            player.sort = mmr + random()*75;
            record[won ? 'wins' : 'losses']++;
          }
        }
        for (let index=pool.length-1; index>=0; index--) {
          if (random() < .48) pool.splice(index,1);
        }
      }
    }
    data.simulatedThrough = date;
  }

  function initialState() {
    return { model:3, next:0, players:{}, peaks:{}, queues:{}, history:[], active:null };
  }

  return { validMode, rank: (mmr,mode) => rankDetails(mmr,mode).title, rankDetails,
    nativeTier: (mmr,mode) => titles.indexOf(rankDetails(mmr,mode).title) + 1, rating, peak, upgrade,
    leaderboard, findMatch, adjustment, simulateDay, initialState };
}

function installCareerRanked(engine, rules, scoreBug, curtain) {
  const keys = ['setDayNote','fixtureById','teamById','sideLineup','lineupFor','userSideId','applyUserResult','nextUserSeries','migrateState'];
  if (!engine || !keys.every(key => typeof engine[key] === 'function') || engine.setDayNote.rlcRanked) return false;

  function wrap(key, handler) {
    const native = engine[key];
    engine[key] = Object.assign(function (...args) { return handler.call(this, native, ...args); }, native);
  }
  const active = state => state?.rlcRanked?.active;
  const ownFixture = (state, fixture) => Boolean(fixture?.rlcRanked && active(state)?.fixture.id === fixture.id);
  const ownSide = (state, id) => active(state)?.teams.find(team => team.id === id);
  const fail = rankedError => ({ ok:false, rankedError });

  wrap('setDayNote', function (native, state, day, text) {
    if (day !== 'rlc-ranked-queue/v1') return native.apply(this, [state, day, text]);
    const mode = Number(text);
    if (!rules.validMode(mode)) return fail('playlist');
    if (!state || state.pendingMatch != null || state.sacked || state.freeAgency) return fail('busy');
    rules.upgrade(state);
    const match = rules.findMatch(state, mode);
    if (!match) return fail('roster');

    const data = state.rlcRanked ??= rules.initialState();
    const id = 700000000 + ++data.next;
    const teams = [
      { id:id * 2, name:'Blue', tag:'BLU', color:'#3f85c5', playerIds:match.home.map(player => player.id) },
      { id:id * 2 + 1, name:'Orange', tag:'ORG', color:'#d48742', playerIds:match.away.map(player => player.id) },
    ];
    const fixture = { id, homeId:teams[0].id, awayId:teams[1].id, date:state.currentDate,
      bestOf:1, played:false, spectating:false, games:[], homeWins:0, awayWins:0, rlcRanked:true };
    data.active = { fixture, teams, mode, ...match };
    return { ok:true };
  });
  engine.setDayNote.rlcRanked = true;
  let presentation, presentingState, completedAt = 0, completedResult;
  engine.setDayNote.rlcRankedAbandon = report => {
    const state = presentingState;
    if (!state?.liveGame || !presentation || presentation.played || state.pendingMatch !== presentation.id ||
        String(report?.matchId) !== String(presentation.id) || report.abandoned !== true || report.estimated ||
        !Number.isSafeInteger(report.seq) || report.seq <= Math.max(state.matchResultAfter || 0,state.lastResultSeq || 0)) return false;
    settle(state,presentation,report,false,true);
    return true;
  };
  engine.setDayNote.rlcRankedPresentation = () => presentation;
  engine.setDayNote.rlcRankedResult = () => completedResult;
  engine.setDayNote.rlcRankedMatch = () => {
    const active = presentingState?.rlcRanked?.active;
    return active && active.fixture === presentation && !presentation.played ? active : null;
  };
  engine.setDayNote.rlcRankedCompleted = () => {
    const recorded = completedAt && Date.now() - completedAt < 60000;
    completedAt = 0;
    return Boolean(recorded);
  };

  if (typeof scoreBug?.specFor === 'function') {
    const native = scoreBug.specFor;
    scoreBug.specFor = function (options, ...args) {
      return options?.fx?.rlcRanked ? null : native.call(this, options, ...args);
    };
  }
  if (typeof curtain?.raise === 'function' && typeof curtain.render === 'function' &&
      typeof curtain.renderHub === 'function') {
    const { raise, render, renderHub } = curtain;
    curtain.raise = function (options, ...args) {
      if (presentation && String(options?.matchId) === String(presentation.id)) {
        curtain.lower?.(options.dir);
        return -1;
      }
      return raise.call(this, options, ...args);
    };
    curtain.render = function (options, ...args) {
      return options?.at === -1 ? Promise.resolve({ ready:false }) : render.call(this, options, ...args);
    };
    curtain.renderHub = function (options, ...args) {
      return options?.at === -1 ? Promise.resolve({ ready:false }) : renderHub.call(this, options, ...args);
    };
  }

  function runWithLadder(native,state,...args) {
    const before = Date.parse(state?.currentDate);
    const result = native.call(this,state,...args);
    const after = Date.parse(state?.currentDate);
    if (Number.isFinite(before) && after > before) {
      const day = 86400000;
      for (let now=Math.max(before+day,after-364*day); now<=after; now+=day)
        rules.simulateDay(state,new Date(now).toISOString().slice(0,10));
    }
    return result;
  }

  for (const key of ['advance','startNextSeason'])
    if (typeof engine[key] === 'function') wrap(key,runWithLadder);

  wrap('fixtureById', function (native, state, id) {
    const fixture = active(state)?.fixture;
    return fixture?.id === id && fixture ? fixture : native.call(this, state, id);
  });
  wrap('teamById', function (native, state, id) {
    return ownSide(state, id) ?? native.call(this, state, id);
  });
  wrap('sideLineup', function (native, state, fixture, ...args) {
    if (ownFixture(state, fixture)) {
      presentation = fixture;
      presentingState = state;
      return active(state).teams[0].playerIds.slice();
    }
    if (fixture && (!presentation || state?.pendingMatch !== presentation.id)) presentation = presentingState = null;
    return native.call(this, state, fixture, ...args);
  });
  wrap('userSideId', function (native, state, fixture, ...args) {
    return ownFixture(state, fixture) ? fixture.homeId : native.call(this, state, fixture, ...args);
  });
  wrap('lineupFor', function (native, state, team, fixture, ...args) {
    const side = ownSide(state, team?.id);
    return side ? side.playerIds.slice() : native.call(this, state, team, fixture, ...args);
  });
  wrap('nextUserSeries', function (native, state, random, finishedId, ...args) {
    if (active(state)?.fixture.id === finishedId && finishedId != null) return;
    return runWithLadder.call(this,native,state,random,finishedId,...args);
  });
  wrap('migrateState', function (native, state, ...args) {
    if (active(state)?.fixture.id === state?.pendingMatch && state?.pendingMatch != null) {
      state.pendingMatch = null;
      state.liveGame = false;
      delete state.matchResultAfter;
    }
    const result = native.call(this, state, ...args);
    rules.upgrade(state);
    return result;
  });
  wrap('applyUserResult', function (native, state, fixture, report, ...args) {
    if (!ownFixture(state, fixture)) return native.call(this, state, fixture, report, ...args);
    if (fixture.played) return { seriesOver:true, alreadyPlayed:true };
    const forfeited = Boolean(report?.rlcForfeit);
    const { teamGoals:goals, oppGoals:against } = report?.rlcForfeit || report || {};
    if (state.pendingMatch !== fixture.id || report?.abandoned || report?.estimated ||
        ![goals, against].every(value => Number.isSafeInteger(value) && value >= 0) || (!forfeited && goals === against) ||
        (report?.matchId != null && String(report.matchId) !== String(fixture.id)))
      return { error:'No completed ranked game was recorded.' };

    return settle(state,fixture,report,!forfeited && goals > against,false);
  });

  function settle(state,fixture,report,won,abandoned) {
    const data = state.rlcRanked;
    const { mode, home, away } = data.active;
    const score = report.rlcForfeit || report;
    const goals = Number.isSafeInteger(score.teamGoals) ? score.teamGoals : null;
    const against = Number.isSafeInteger(score.oppGoals) ? score.oppGoals : null;
    for (const [team, opponent, victory] of [[home,away,won],[away,home,!won]]) {
      for (const player of team) {
        const ratings = data.players[player.id] ??= {};
        const peaks = (data.peaks ??= {})[player.id] ??= {};
        const earlyLeavePenalty = abandoned && player.id === state.userPlayerId ? 4 : 0;
        const change = rules.adjustment(player,team,opponent,mode,victory) - earlyLeavePenalty;
        ratings[mode] = Math.min(4000, Math.max(0, player.mmr + change));
        peaks[mode] = Math.max(peaks[mode] ?? 0, player.mmr, ratings[mode]);
      }
    }
    const mmr = data.players[state.userPlayerId][mode];
    const totals = data.queues[mode] ??= { wins:0, losses:0 };
    totals[won ? 'wins' : 'losses']++;
    data.history.unshift({ id:fixture.id, date:fixture.date, mode, goals, against, won, mmr, abandoned,
      ...(report.rlcForfeit ? { forfeited:true } : {}),
      delta:mmr-home[0].mmr, teammates:home.slice(1).map(player => player.name),
      opponents:away.map(player => player.name) });
    data.history.length = Math.min(data.history.length, 100);
    Object.assign(fixture, { played:true, userPlayed:true, homeGoals:goals, awayGoals:against,
      homeWins:Number(won), awayWins:Number(!won) });
    if (!abandoned) {
      completedAt = Date.now();
      completedResult = { mode, players:[...home,...away].map((player,index) => {
        const rating = data.players[player.id][mode];
        const tier = rules.nativeTier(rating,mode);
        const oldTier = rules.nativeTier(player.mmr,mode);
        const { title, division } = rules.rankDetails(rating,mode);
        return { name:player.name, rating, previous:player.mmr, tier, oldTier, title, division, local:index === 0 };
      }) };
    }
    fixture.games.push({ homeGoals:goals, awayGoals:against, overtime:Boolean(report.overtime), left:abandoned });
    return { seriesOver:true, gameNo:1, bestOf:1, homeWins:fixture.homeWins, awayWins:fixture.awayWins };
  }
  return true;
}

module.exports = { careerRankedRules, installCareerRanked };
