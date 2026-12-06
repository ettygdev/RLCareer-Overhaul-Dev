'use strict';

function installCareerWikiUi(data, ranked, catalog, camera = {}, equipment = []) {
  if (typeof BIG_LISTS === 'undefined' || typeof homeHtml !== 'function' ||
      document.getElementById('rlc-wiki-style')) return;
  const t = (en,fr) => /^fr\b/i.test(document.documentElement.lang) ? fr : en;
  const name = () => t('Career Wiki','Encyclopédie de carrière');
  const none = '—';
  const date = value => value ? esc(fmtDate(value)) : none;
  const money = value => Number.isFinite(value) ? esc(fmtMoney(value)) : none;
  const clean = value => String(value ?? '').normalize('NFD').replace(/[\u0300-\u036f]/g,'').toLowerCase();
  const metrics = [['goals','Goals','Buts'],['assists','Assists','Passes'],['saves','Saves','Arrêts'],
    ['shots','Shots','Tirs'],['demos','Demos','Démos'],['points','Score','Score'],['mvps','MVP','MVP']];
  let section = 'players', search = '', page = 0, selected = '', article = 'overview', save, current, cached;

  function seasons() {
    if (current !== C()) { current = C(); cached = data.competitions(current); }
    return cached;
  }
  const coachList = () => [...(catalog.profiles || []),...(C().rlcCoaches?.customProfiles || [])];
  const club = (id, season) => season?.clubs?.[id] || teamById(id)?.name || none;
  const photo = player => typeof faceHtml === 'function' ? faceHtml(player.name,player.id,'rlc-wiki-photo') : '';
  const row = cells => '<tr>' + cells.map(cell => '<td>' + cell + '</td>').join('') + '</tr>';
  const grid = (head, rows) => '<div class="rlc-wiki-scroll"><table class="tbl"><thead><tr>' +
    head.map(label => '<th scope="col">' + label + '</th>').join('') +
    '</tr></thead><tbody>' + rows.join('') + '</tbody></table></div>';
  const open = (id, label) => '<button type="button" class="rlc-wiki-link" data-wiki-open="' + esc(id) + '">' + esc(label) + '</button>';
  const eventKey = (season,event) => season.season + ':' + event.id;
  const noData = () => '<p class="rlc-wiki-muted">' + t('No recorded data.','Aucune donnée enregistrée.') + '</p>';
  const heading = label => '<h3>' + label + '</h3>';
  const countries = nation => nation && typeof nationText === 'function' ? nationText(nation) : nation;
  const tuple = (k,v) => v == null || v === '' ? '' : '<div><dt>' + k + '</dt><dd>' + esc(v) + '</dd></div>';
  const source = href => typeof href === 'string' && /^https:\/\//.test(href)
    ? '<a href="' + esc(href) + '" target="_blank" rel="noopener noreferrer">' + t('Source profile','Fiche source') + '</a>' : '';

  function rankedTable(player) {
    return grid([t('Playlist','File'),t('Rank','Rang'),'MMR',t('Peak MMR','MMR max.'),t('Games','Matchs'),t('Source','Source')],
      [1,2,3].map(mode => {
        const { mmr,source,observedOn } = ranked.rating(C(),player,mode);
        const { title,division } = ranked.rankDetails(mmr,mode);
        const activity = (player.id === C().userPlayerId ? C().rlcRanked?.queues : C().rlcRanked?.simulated?.[player.id])?.[mode];
        return row([mode+'v'+mode,esc(title+(division?' Division '+division:'')),mmr,ranked.peak(C(),player,mode),
          activity ? activity.wins + activity.losses : 0,
          source === 'observed' ? t('Observed','Observé') + ' · ' + esc(observedOn)
            : source === 'estimated' ? t('Estimated','Estimé') : t('Career','Carrière')]);
      }));
  }

  function playerStats(player) {
    const rows = data.stats(C(),player);
    const seasonRow = rows.find(stats => Number(stats.season) === C().season);
    if (seasonRow && player.season?.mvps != null) {
      seasonRow.totals = {...seasonRow.totals,mvps:player.season.mvps};
      seasonRow.coverage = {...seasonRow.coverage,mvps:player.season.games};
    }
    const show = (stats, key) => {
      const total = stats.totals?.[key], count = stats.coverage?.[key];
      if (!Number.isFinite(total) || !count) return none;
      const mark = key === 'demos' && stats.estimatedDemos ? '†' : '';
      return total + mark + (key === 'mvps' ? '' : ' <small>('+ (total/count).toFixed(2) + ')</small>');
    };
    return grid([t('Season','Saison'),t('Games','Manches'),...metrics.map(([,en,fr]) => t(en,fr)),t('Shot %','Précision')],
      rows.map(stats => row([stats.season ?? t('All time','Toute la carrière'),stats.games || none,
        ...metrics.map(([key]) => show(stats,key)),
        stats.accuracy?.[1] ? (100*stats.accuracy[0]/stats.accuracy[1]).toFixed(1)+'%' : none]))) +
      '<p class="rlc-wiki-muted">' + t('Per-game averages use recorded games. † Includes estimated demos.','Les moyennes utilisent les manches renseignées. † Démos en partie estimées.') + '</p>';
  }

  function eventLink(season,event) {
    return '<button type="button" class="rlc-wiki-link" data-wiki-event="'+esc(eventKey(season,event))+'">'+esc(event.name)+'</button>';
  }
  function lastSeries(event,team) {
    const result = event.results.findLast(entry => entry.home===team || entry.away===team);
    if (!result) return null;
    return result.home===team ? { us:result.homeWins, them:result.awayWins, rival:result.away }
      : { us:result.awayWins, them:result.homeWins, rival:result.home };
  }

  function awardTable(achievements, personal) {
    if (!achievements.length) return noData();
    return grid([t('Date','Date'),t('Place','Place'),t('Circuit','Circuit'),t('Event','Événement'),
      t('Club','Club'),t('Last series','Dernière série'),t('Club prize','Dotation du club'),
      ...(personal ? [t('Personal share','Part personnelle')] : [])],
      achievements.slice().sort((a,b)=>String(b.event.end || '').localeCompare(String(a.event.end || '')))
        .map(({season,event,placing,share}) => {
          const last = lastSeries(event,placing.team);
          const badge = '<strong class="rlc-wiki-place" data-place="'+esc(placing.place)+'">'+esc(placing.place)+'</strong>';
          return row([date(event.end),badge,esc(event.kind || none),eventLink(season,event),esc(club(placing.team,season)),
            last ? esc(last.us+'–'+last.them+' · '+club(last.rival,season)) : none,
            money(placing.prize),...(personal ? [money(share)] : [])]);
        }));
  }

  function settings(player) {
    const profile = player.real && camera.profiles?.find(([handle]) => clean(handle) === clean(player.name));
    const team = teamById(player.teamId);
    const gear = equipment.map(([key,en,fr,choices]) => {
      const index = team?.rlcLoadouts?.[player.id]?.[key] ?? team?.rlcEquipment?.[key];
      const choice = choices[index];
      return choice ? [t(en,fr),esc(choice[0]+' '+choice[1])] : null;
    }).filter(Boolean);
    const names = [t('FOV','Champ de vision'),t('Height','Hauteur'),t('Angle','Angle'),t('Distance','Distance'),
      t('Stiffness','Rigidité'),t('Swivel','Pivotement'),t('Transition','Transition')];
    return heading(t('Camera settings','Paramètres caméra')) +
      (profile ? grid(names,[row(profile.slice(1).map(esc))])+'<p class="rlc-wiki-muted">'+
        esc(camera.checked || '')+' · '+source(camera.source)+'</p>' : noData()) +
      heading(t('Career hardware','Matériel en carrière')) +
      (gear.length ? grid(gear.map(([key])=>key),[row(gear.map(([,value])=>value))]) : noData());
  }

  function playerProfile(player) {
    const all = seasons();
    const clubs = data.associations(C(),player,all);
    const national = data.international(C(),player);
    const personal = player.id === C().userPlayerId && typeof isPlayerMode === 'function' && isPlayerMode();
    const achievements = [], awards = [];
    for (const season of all) for (const event of season.events) {
      for (const team of event.players?.[player.id] || []) {
        const placing = event.placings.find(entry => entry.team === team);
        if (placing) achievements.push({season,event,placing,share:personal ? event.share : undefined});
      }
      for (const result of event.results) {
        if (result.mvp === player.id) awards.push({season,event,result});
      }
    }
    const paid = personal ? all.map(entry => entry.ownPrizes).filter(Number.isFinite) : [];
    const clubPrizes = achievements.map(entry => entry.placing.prize).filter(Number.isFinite);
    const title = achievements.filter(entry=>entry.placing.place===1);
    const region = (C().regions || []).find(entry=>entry.id===teamById(player.teamId)?.region);
    const info = '<aside class="rlc-wiki-infobox">'+photo(player)+heading(t('Player information','Informations joueur'))+
      '<dl>'+tuple(t('Name','Nom'),player.realName || player.name)+tuple(t('Nationality','Nationalité'),countries(player.nation))+
      tuple(t('Born','Naissance'),player.birthDate ? fmtDate(player.birthDate) : '')+tuple(t('Age','Âge'),player.age)+
      tuple(t('Region','Région'),region?.name || region?.short || player.home)+tuple(t('Status','Statut'),player.retired?t('Retired','Retraité'):t('Active','Actif'))+
      tuple(t('Role','Rôle'),t('Player','Joueur'))+tuple(t('Team','Équipe'),club(player.teamId))+
      tuple(t('Overall','Note'),player.rating)+tuple(t('Career club prizes','Dotations des clubs en carrière'),clubPrizes.length ? fmtMoney(clubPrizes.reduce((a,b)=>a+b,0)) : '')+
      tuple(t('Recorded personal prizes','Gains personnels enregistrés'),paid.length ? fmtMoney(paid.reduce((a,b)=>a+b,0)) : '')+'</dl>'+
      (player.url ? heading(t('Links','Liens'))+source(player.url) : '')+
      heading(t('Championships','Titres'))+(title.length ? '<ul>'+title.map(({season,event})=>'<li>'+eventLink(season,event)+'</li>').join('')+'</ul>' : noData())+
      heading(t('Club history','Structures'))+(clubs.length ? grid([t('Period','Période'),t('Club','Club')],clubs.map(entry =>
        row([date(entry.date)+' – '+(entry.current?t('Present','Présent'):date(entry.until)),esc(entry.name || club(entry.club))]))) : noData())+
      (national.length ? heading(t('National team history','Sélection nationale'))+
        grid([t('Event','Événement'),t('Team','Équipe'),t('Place','Place')],
          national.map(entry=>row([esc(entry.name),esc(entry.country || none),entry.place ?? none]))) : '')+'</aside>';
    let body;
    if (article==='results') body = heading(t('Competition results','Résultats en compétition'))+awardTable(achievements,personal);
    else if (article==='awards') body = heading(t('Awards','Distinctions'))+(awards.length ?
      grid([t('Date','Date'),t('Event','Événement'),t('Award','Distinction'),t('Series','Série')],
        awards.slice().reverse().map(({season,event,result}) => row([date(result.date),eventLink(season,event),
          t('Series MVP','MVP de série'),esc(club(result.home,season)+' – '+club(result.away,season))]))) : noData());
    else body = heading(t('Biography','Biographie'))+'<p>'+esc(player.name)+' · '+esc(countries(player.nation) || none)+' · '+
      esc(club(player.teamId))+'</p>'+settings(player)+heading(t('Ranked','Classé'))+rankedTable(player)+
      heading(t('Season and career statistics','Statistiques par saison et en carrière'))+playerStats(player);
    return '<article class="rlc-wiki-profile"><header><div><h2>'+esc(player.name)+'</h2></div></header>'+
      '<nav class="rlc-wiki-nav">'+[['overview','Overview','Aperçu'],['results','Results','Résultats'],['awards','Awards','Distinctions']].map(([key,en,fr])=>
        '<button type="button" class="btn sm '+(article===key?'primary':'ghost')+'" data-wiki-article="'+key+
        '" aria-pressed="'+(article===key)+'">'+t(en,fr)+'</button>').join('')+'</nav><div class="rlc-wiki-article">'+
      '<div class="rlc-wiki-content">'+body+'</div>'+info+'</div></article>';
  }

  function coachProfile(coach) {
    const staff = C().rlcCoaches || {};
    const moves = (staff.moves || []).filter(move => move.id === coach.id).sort((a,b)=>a.date.localeCompare(b.date));
    const owner = Object.entries(staff.clubs || {}).find(([,id])=>id===coach.id)?.[0];
    const currentClub = owner != null ? club(Number(owner)) : moves.length ? null : coach.club;
    const achievements = [];
    for (const season of seasons()) for (const event of season.events) {
      if (!event.end || !event.placings.length) continue;
      const move = moves.findLast(entry => entry.date <= event.end);
      if (!move || move.to == null) continue;
      const placing = event.placings.find(entry => entry.team === move.to);
      if (placing) achievements.push({season,event,placing});
    }
    const image = /^data:image\/(?:jpeg|png|webp);base64,[A-Za-z0-9+/=]+$/.test(coach.portrait || '')
      ? '<img class="rlc-wiki-photo" alt="" src="'+esc(coach.portrait)+'">' : '';
    return `<article class="rlc-wiki-profile"><header>${image}<div><h2>${esc(coach.name)}</h2>
      <p>${esc([coach.realName,countries(coach.nation),currentClub].filter(Boolean).join(' · '))}</p></div></header>
      <dl>${tuple(t('Training','Entraînement'),coach.training != null ? '+'+coach.training+'%' : '')}
      ${tuple(t('Mental coaching','Préparation mentale'),coach.mental)}${tuple(t('Region','Région'),coach.region)}
      ${tuple(t('Status','Statut'),coach.status)}</dl>${source(coach.url)}
      ${heading(t('Coaching history','Parcours de coach'))}
      ${moves.length ? grid([t('Date','Date'),t('From','Départ'),t('To','Arrivée')],moves.map(move =>
        row([date(move.date),esc(club(move.from)),esc(club(move.to))]))) :
        coach.club ? '<p>'+esc(coach.club)+'</p>' : noData()}
      ${heading(t('Club results during recorded appointments','Résultats des clubs pendant les mandats enregistrés'))}
      ${awardTable(achievements,false)}
    </article>`;
  }

  function eventProfile(season,event) {
    return `<article class="rlc-wiki-profile"><header><div><h2>${esc(event.name)}</h2>
      <p>${t('Season','Saison')} ${season.season} · ${date(event.start)} – ${date(event.end)}</p></div></header>
      ${event.champion == null ? '' : '<p><strong>'+t('Champion','Champion')+'</strong> · '+esc(club(event.champion,season))+'</p>'}
      ${heading(t('Final standings','Classement final'))}
      ${event.placings.length ? grid([t('Place','Place'),t('Club','Club'),'Points',t('Prize money','Dotation')],
        event.placings.map(place => row([place.place,esc(club(place.team,season)),place.points??none,money(place.prize)]))) : noData()}
      ${heading(t('Series results','Résultats des séries'))}
      ${event.results.length ? grid([t('Date','Date'),t('Stage','Phase'),t('Home','Domicile'),t('Score','Score'),t('Away','Extérieur')],
        event.results.map(result => row([date(result.date),esc(result.stage || none),esc(club(result.home,season)),
          (result.homeWins??none)+'–'+(result.awayWins??none),esc(club(result.away,season))]))) : noData()}
    </article>`;
  }

  function entries() {
    if (section === 'events') return seasons().flatMap(season => season.events.map(event => ({
      id:eventKey(season,event), title:event.name, subtitle:t('Season','Saison')+' '+season.season+' · '+event.kind,
      detail:() => eventProfile(season,event)
    })));
    if (section === 'coaches') return coachList().map(coach => ({
      id:String(coach.id),title:coach.name,subtitle:coach.club || coach.region,detail:() => coachProfile(coach)
    })).sort((a,b)=>a.title.localeCompare(b.title));
    return (C().players || []).map(player => ({
      id:String(player.id),title:player.name,subtitle:player.retired ? t('Retired','Retraité') : club(player.teamId),
      detail:() => playerProfile(player)
    })).sort((a,b)=>a.title.localeCompare(b.title));
  }

  BIG_LISTS.rlcWiki = { title:name, render() {
    if (save !== S.saveId) { save = S.saveId; section='players'; search=selected=''; page=0; article='overview'; }
    const roster = entries();
    const query = clean(search.trim());
    const filtered = roster.filter(entry => clean(entry.title + ' ' + (entry.subtitle || '')).includes(query));
    const max = Math.max(0,Math.ceil(filtered.length/16)-1);
    page = Math.max(0,Math.min(max,page));
    const profile = roster.find(entry => entry.id === selected);
    return `<div class="rlc-wiki">
      <nav class="rlc-wiki-nav">${[['players','Players','Joueurs'],['coaches','Coaches','Coachs'],['events','RLCS','RLCS']].map(([key,en,fr]) =>
        '<button type="button" class="btn sm '+(section===key?'primary':'ghost')+'" data-rlc-wiki-tab="'+key+
        '" aria-pressed="'+(section===key)+'">'+t(en,fr)+'</button>').join('')}</nav>
      <div class="rlc-wiki-layout"><aside class="rlc-wiki-index">
        <form data-wiki-search><label>${t('Search','Rechercher')} <input type="search" name="query" value="${esc(search)}"></label>
          <button type="submit" class="btn sm">${t('Find','OK')}</button></form>
        <ol>${filtered.slice(page*16,(page+1)*16).map(entry => '<li>'+open(entry.id,entry.title)+
          '<small>'+esc(entry.subtitle||'')+'</small></li>').join('')}</ol>
        ${filtered.length ? '<div class="rlc-wiki-nav"><button type="button" class="btn sm" data-wiki-page="-1" '+(!page?'disabled':'')+'>‹</button>'+
          '<span>'+(page+1)+' / '+(max+1)+'</span><button type="button" class="btn sm" data-wiki-page="1" '+
          (page===max?'disabled':'')+'>›</button></div>' : noData()}
      </aside>${profile ? profile.detail() : '<p class="rlc-wiki-muted">'+t('Select a profile or event.','Sélectionne un profil ou un événement.')+'</p>'}</div>
    </div>`;
  }};

  const home = homeHtml;
  homeHtml = function (...args) {
    const html = home.apply(this,args);
    if (!S?.career) return html;
    const view = document.createElement('template');
    view.innerHTML = html;
    const column = view.content.querySelector('.home-left');
    if (!column) return html;
    const button = '<button type="button" class="btn sm ghost" data-action="see-all" data-key="rlcWiki">'+name()+'</button>';
    const card = column.querySelector('.rlc-ranked-summary');
    if (card) card.insertAdjacentHTML('beforeend',button);
    else column.insertAdjacentHTML('beforeend',button);
    return view.innerHTML;
  };

  document.addEventListener('submit', event => {
    if (bigList !== 'rlcWiki' || !event.target.matches('[data-wiki-search]')) return;
    event.preventDefault();
    search=event.target.elements.query.value;
    page=0;
    renderWindows();
  });
  document.addEventListener('click', event => {
    if (bigList !== 'rlcWiki') return;
    const button = event.target.closest('[data-rlc-wiki-tab],[data-wiki-open],[data-wiki-page],[data-wiki-event],[data-wiki-article]');
    if (!button || button.disabled) return;
    if (button.dataset.rlcWikiTab) { section=button.dataset.rlcWikiTab; selected=search=''; page=0; }
    else if (button.dataset.wikiOpen) { selected=button.dataset.wikiOpen; article='overview'; }
    else if (button.dataset.wikiArticle) article=button.dataset.wikiArticle;
    else if (button.dataset.wikiEvent) { section='events'; selected=button.dataset.wikiEvent; search=''; page=0; }
    else page+=Number(button.dataset.wikiPage);
    renderWindows();
  });

  const style = document.createElement('style');
  style.id = 'rlc-wiki-style';
  style.textContent = `
    .rlc-wiki,.rlc-wiki-profile { display:grid; gap:12px; min-width:0; }
    .rlc-wiki h2,.rlc-wiki h3,.rlc-wiki p { margin:0; }
    .rlc-wiki-nav,.rlc-wiki-index form { display:flex; flex-wrap:wrap; gap:8px; align-items:center; }
    .rlc-wiki-layout { display:grid; grid-template-columns:minmax(190px,1fr) minmax(0,3fr); gap:16px; }
    .rlc-wiki-index,.rlc-wiki-profile { align-self:start; border:1px solid var(--line); background:var(--panel);
      border-radius:6px; padding:14px; }
    .rlc-wiki-index ol { list-style:none; margin:10px 0; padding:0; }
    .rlc-wiki-index li { padding:5px 0; border-block-end:1px solid var(--rule); }
    .rlc-wiki-index small { display:block; color:var(--text-dim); }
    .rlc-wiki-index input { width:100%; min-width:0; padding:6px; font:inherit;
      background:var(--panel-2); color:var(--text); border:1px solid var(--line); }
    .rlc-wiki-index label { flex:1 1 100%; }
    .rlc-wiki-profile header { display:flex; align-items:center; gap:12px; padding:12px 0; border-block-end:1px solid var(--rule); }
    .rlc-wiki-article { display:grid; grid-template-columns:minmax(0,1fr) minmax(170px,29%); gap:16px; }
    .rlc-wiki-content,.rlc-wiki-infobox { display:grid; gap:9px; align-self:start; min-width:0; }
    .rlc-wiki-content h3 { margin-block-start:5px; padding-block-end:5px; border-block-end:1px solid var(--rule); }
    .rlc-wiki-infobox { background:var(--panel-2); padding:10px; border:1px solid var(--rule); border-radius:5px; }
    .rlc-wiki-infobox h3 { background:var(--raise); padding:6px; font-size:1em; }
    .rlc-wiki-infobox dl { grid-template-columns:1fr; gap:2px; }
    .rlc-wiki-infobox dl div { padding:5px; display:flex; gap:6px; justify-content:space-between; }
    .rlc-wiki-infobox dd { margin:0; text-align:end; }
    .rlc-wiki-infobox .rlc-wiki-photo { width:min(80%,138px); height:auto; aspect-ratio:1; justify-self:center; }
    .rlc-wiki-infobox ul { padding-inline-start:18px; margin:0; }
    .rlc-wiki-place { background:var(--raise); border-radius:4px; padding:2px 6px; }
    .rlc-wiki-place[data-place="1"] { color:var(--gold); }
    @media (max-width:980px) { .rlc-wiki-article { grid-template-columns:minmax(0,1fr); } .rlc-wiki-infobox { grid-row:1; } }
    .rlc-wiki-photo { inline-size:58px; block-size:58px; object-fit:cover; border-radius:6px; }
    .rlc-wiki-profile dl { display:grid; gap:8px; grid-template-columns:repeat(auto-fit,minmax(120px,1fr)); margin:0; }
    .rlc-wiki-profile dl div { background:var(--panel-2); border-radius:4px; padding:8px; }
    .rlc-wiki-profile dd { margin:3px 0 0; font-weight:700; }
    .rlc-wiki-scroll { overflow:auto; }
    .rlc-wiki-scroll .tbl { table-layout:auto; }
    .rlc-wiki-scroll :is(th,td) { text-align:start; white-space:nowrap; padding:6px 8px; }
    .rlc-wiki-link { border:0; background:none; color:var(--accent); text-align:start; font:inherit; font-weight:650; cursor:pointer; padding:0; }
    .rlc-wiki-link:is(:hover,:focus-visible) { text-decoration:underline; }
    .rlc-wiki-muted,.rlc-wiki-profile dt { color:var(--text-dim); }
    @media (max-width:760px) { .rlc-wiki-layout { grid-template-columns:minmax(0,1fr); } .rlc-wiki-index ol { max-height:190px; overflow:auto; } }
  `;
  document.head.append(style);
  if (S?.career && tab === 'home') render();
}

module.exports={installCareerWikiUi};
