'use strict';

function careerWikiData() {
  const keys = ['goals','assists','saves','shots','demos','points'];

  function stats(career, player) {
    const seasons = Object.entries(career.rlcMatchStats || {}).sort(([a],[b]) => Number(b)-Number(a))
      .filter(([,rows]) => rows?.[player.id]).map(([season,rows]) => ({season,...rows[player.id]}));
    const total = { games:0, totals:{}, coverage:{}, accuracy:[0,0,0], estimatedDemos:0 };
    for (const row of seasons) {
      total.games += row.games || 0;
      total.estimatedDemos += row.estimatedDemos || 0;
      for (const key of keys) {
        total.totals[key] = (total.totals[key] || 0) + (row.totals?.[key] || 0);
        total.coverage[key] = (total.coverage[key] || 0) + (row.coverage?.[key] || 0);
      }
      for (let i=0;i<total.accuracy.length;i++) total.accuracy[i] += row.accuracy?.[i] || 0;
    }
    const careerNative = player.career || {};
    for (const key of ['games','goals','assists','saves','shots','mvps']) {
      if (!Number.isFinite(careerNative[key])) continue;
      if (key === 'games') total.games = Math.max(total.games, careerNative.games);
      else if (key === 'mvps' || !total.coverage[key]) {
        total.totals[key] = careerNative[key];
        total.coverage[key] = careerNative.games || 0;
      }
    }
    return [{ season:null,...total },...seasons];
  }

  function captureSeason(state) {
    const events = (state.events || []).filter(event => !event.skipped).map(event => ({
      id:event.id, name:event.name, kind:event.kind, stage:event.stage, start:event.startDate,
      end:event.endDate, champion:event.championId, share:event.myShare,
      placings:(event.standings || []).filter(row => Number.isInteger(row.placement)).map(row => ({
        team:row.teamId, place:row.placement, points:row.points, prize:row.prize
      })), results:[], players:{}
    }));
    const byId = new Map(events.map(event => [event.id,event]));
    const rosters = new Map();
    for (const fixture of state.fixtures || []) {
      const event = byId.get(fixture.eventId);
      if (!event || !fixture.played || fixture.rlcRanked === true) continue;
      event.results.push({ date:fixture.date, stage:fixture.stage, home:fixture.homeId, away:fixture.awayId,
        homeWins:fixture.homeWins, awayWins:fixture.awayWins, mvp:fixture.mvpId });
      const seen = rosters.get(event) || new Map();
      for (const game of fixture.games || []) {
        for (const [team, lines] of [[fixture.homeId,game.homeLines],[fixture.awayId,game.awayLines]]) {
          for (const player of lines || []) {
            if (player.id == null) continue;
            const clubs = seen.get(player.id) || new Set();
            clubs.add(team);
            seen.set(player.id,clubs);
          }
        }
      }
      rosters.set(event,seen);
    }
    for (const [event,seen] of rosters) {
      event.players = Object.fromEntries([...seen].map(([id,clubs]) => [id, [...clubs]]));
    }
    return { season:state.season, clubs:Object.fromEntries((state.teams || []).map(team => [team.id,team.name])),
      ownPrizes:state.careerContract?.earned?.season === state.season ? state.careerContract?.earned?.prize : undefined,
      events };
  }

  function competitions(career) {
    const seasons = {...career.rlcWiki?.seasons};
    if (career.lastSeason && !seasons[career.lastSeason.season]) {
      const archive = career.lastSeason;
      seasons[archive.season] = { season:archive.season, clubs:{}, events:(archive.champions || []).map((entry,index) => ({
        id:index, name:entry.name, kind:entry.kind, stage:'done', champion:entry.teamId, placings:[],results:[],players:{}
      })) };
    }
    seasons[career.season] = captureSeason(career);
    return Object.values(seasons).sort((a,b) => b.season-a.season);
  }

  function associations(career, player, seasons) {
    const log = career.rlcWiki?.clubs?.[player.id] || [];
    const rows = log.map((entry,index) => ({...entry, until:log[index+1]?.date, current:!log[index+1]}))
      .filter(entry => entry.club != null);
    const known = new Set(rows.map(entry => entry.club));
    for (const season of seasons.slice().reverse()) for (const event of season.events) {
      for (const club of event.players?.[player.id] || []) {
        if (known.has(club)) continue;
        known.add(club);
        rows.push({club,date:event.start,name:season.clubs[club]});
      }
    }
    if (player.teamId != null && !known.has(player.teamId))
      rows.push({club:player.teamId,date:player.signedDate,current:true});
    return rows.sort((a,b) => String(a.date || '').localeCompare(String(b.date || '')));
  }

  function international(career, player) {
    return (career.intl?.cups || []).flatMap(cup => Object.entries(cup.squads || {})
      .filter(([,ids]) => Array.isArray(ids) && ids.includes(player.id))
      .map(([id]) => ({ name:cup.name, date:cup.startDate,
        country:career.intl.nations?.find(team => String(team.id) === id)?.name,
        place:cup.placings?.find(entry => String(entry.teamId) === id)?.place })));
  }

  return { stats, captureSeason, competitions, associations, international };
}

function installCareerWiki(engine, tools, ranked) {
  if (!engine?.migrateState || engine.migrateState.rlcWiki) return;
  function collect(state) {
    if (!Array.isArray(state?.players)) return;
    const value = state.rlcWiki ??= { clubs:{}, seasons:{} };
    const teams = new Map((state.teams || []).map(team => [team.id,team.name]));
    const rankedData = state.rlcRanked ??= ranked.initialState();
    ranked.upgrade(state);
    for (const player of state.players) {
      const list = value.clubs[player.id] ??= [];
      const club = player.teamId ?? null;
      if (!list.length || list.at(-1).club !== club)
        list.push({ club, name:teams.get(club), date:player.signedDate || state.currentDate });
      if (player.retired) continue;
      const peak = (rankedData.peaks ??= {})[player.id] ??= {};
      for (const mode of [1,2,3]) peak[mode] = Math.max(peak[mode] || 0,ranked.rating(state,player,mode).mmr);
    }
  }
  for (const key of ['migrateState','generateLeague','advance','completeTransfer','attemptContract','joinFreeAgentClub',
    'startNextSeason','answerContractCounter','acceptCareerOffer','proposeContract']) {
    const native = engine[key];
    if (typeof native !== 'function') continue;
    engine[key] = Object.assign(function (state, ...args) {
      if (key === 'startNextSeason' && Array.isArray(state?.players)) {
        collect(state);
        state.rlcWiki.seasons[state.season] = tools.captureSeason(state);
      }
      const result = native.call(this,state,...args);
      collect(key === 'generateLeague' ? result : state);
      return result;
    },native,{rlcWiki:true});
  }
}

module.exports={careerWikiData,installCareerWiki};
