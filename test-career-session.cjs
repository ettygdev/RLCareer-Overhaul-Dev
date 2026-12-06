'use strict';

const assert = require('node:assert/strict');
const { EventEmitter } = require('node:events');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const test = require('node:test');
const vm = require('node:vm');
const { installCareerSession } = require('./src/career-session.cjs');

test('playing a different fixture after warmup and simulation starts RLBot and retains Rocket League', async t => {
  const root = fs.mkdtempSync(path.join(os.tmpdir(), 'overhaul-session-'));
  const previousToken = process.env.RLC_INVENTORY_LAUNCH_TOKEN;
  const token = 'career-ranked-test';
  process.env.RLC_INVENTORY_LAUNCH_TOKEN = token;
  const desktop = new EventEmitter();
  t.after(() => {
    desktop.emit('closed');
    fs.rmSync(root, { force: true, recursive: true });
    if (previousToken == null) delete process.env.RLC_INVENTORY_LAUNCH_TOKEN;
    else process.env.RLC_INVENTORY_LAUNCH_TOKEN = previousToken;
  });
  const put = (file, content = '') => {
    const target = path.join(root, file);
    fs.mkdirSync(path.dirname(target), { recursive: true });
    fs.writeFileSync(target, content);
    return target;
  };
  put('cfg/plugins.cfg');
  fs.mkdirSync(path.join(root, 'plugins'));
  put('saves/test.json', '{}');
  const spec = put('rlbot_match.json');
  const server = put('RLBotServer.exe');
  const options = { spec, script: put('start_match.py'), python: put('python.exe') };
  const nativeDrillScript = put('resources/rlbot/drills/start_drill.py');
  const gameExe = put('Game/Binaries/Win64/RocketLeague.exe');
  put('resources/rlbot/drills/map/RLCareer_Rings_01_P.udk','ring map');
  put('resources/rlbot/drills/map/RLCareerDrillAssets.upk','shared assets');
  let pid = 123;
  let serverRunning = false;
  let serverStarts = 0;
  let match;
  let lockerPreparedFor = 0;
  const launch = {
    startGameVerbatim() {},
    launchSteamToMenu() {
      assert.equal(fs.readFileSync(path.join(root,'Game/TAGame/CookedPCConsole/mods/rlcareer-drills/RLCareer_Rings_01_P.upk'),'utf8'),'ring map');
      assert.equal(fs.readFileSync(path.join(root,'Game/TAGame/CookedPCConsole/mods/rlcareer-drills/RLCareerDrillAssets.upk'),'utf8'),'shared assets');
    },
    async startMatch(input) {
      match = JSON.parse(fs.readFileSync(input.spec, 'utf8'));
      assert.equal(serverRunning, true);
      assert.equal(lockerPreparedFor, serverStarts);
      return { ok: true };
    }
  };
  const handlers = new Map();
  const status = [];
  let endDrill;
  let stops = 0;
  let returns = 0;
  const commandsSent = [];
  const childOptions = [];
  handlers.set('play-match', async (_event, lineup) => {
    if (!serverRunning) {
      status.push('normal mode');
      return { ok: false };
    }
    fs.writeFileSync(spec, JSON.stringify({ serverPath: server, launcher: 'Epic', cars: lineup }));
    return launch.startMatch(options);
  });
  handlers.set('start-drill', async () => {
    assert.equal(serverRunning,true);
    new cp.ChildProcess().spawn({ file:options.python,
      args:[options.python,nativeDrillScript,'rings','--launcher','Epic'] });
    void new Promise(resolve => { endDrill = resolve; }).then(() => new cp.ChildProcess().spawn({
      file:'taskkill', args:['taskkill','/F','/IM','RocketLeague.exe']
    }));
    return { ok:true };
  });
  handlers.set('stop-drill', () => { stops++; return { ok:true }; });
  const electron = {
    ipcMain: { _invokeHandlers: handlers },
    app: { getPath: () => root, getAppPath: () => path.join(root,'resources','app.asar') },
    dialog: { showMessageBox(_window, options) { assert.fail(options.detail || 'Unexpected server error'); } }
  };
  desktop.webContents = {};
  desktop.isDestroyed = () => false;
  desktop.show = desktop.focus = () => {};
  const league = { setDayNote() {} };
  const rcon = {
    async send(commands) { commandsSent.push(commands); if (commands.includes('unreal_command "disconnect"')) returns++; },
    readConfig(file) {
      assert.equal(file, path.join(root, 'cfg', 'config.cfg'));
      return { port: 9002 };
    },
    async rlcPrepareLocker(config) {
      assert.equal(config.port, 9002);
      await new Promise(resolve => setImmediate(resolve));
      lockerPreparedFor = serverStarts;
      return true;
    }
  };
  const cp = {
    ChildProcess: class { spawn(options) { childOptions.push(options); } },
    execFile(_command, _args, _options, callback) { callback(null, String(pid)); },
    spawn(command, args) {
      assert.equal(command, options.python);
      assert.equal(args[2], options.script);
      assert.equal(args[3], server);
      assert.match(args[1], /start_server_ourselves/);
      const child = new EventEmitter();
      queueMicrotask(() => {
        serverStarts++;
        serverRunning = true;
        child.emit('exit', 0);
      });
      return child;
    }
  };
  const sessionFs = Object.create(fs);
  installCareerSession(electron, desktop, sessionFs, path, cp, launch, rcon, league, '', '', '',
    null, { bakkesModDir: () => root }, null, Buffer.from('local ranked plugin').toString('base64'));

  const state = { fixtures: [{ id: 8, played: false }, { id: 9, played: false }], pendingMatch: null };
  const request = data => league.setDayNote(state, 'rlc-session/v1', JSON.stringify(data));
  const warmup = request({ type: 'prepare', saveId: 'test', fixtureId: 8 });
  launch.launchSteamToMenu({ exe:gameExe });
  state.pendingMatch = warmup.fixtureId;
  fs.writeFileSync(spec, JSON.stringify({ serverPath: server, launcher: 'NoLaunch', cars: ['PEX'] }));
  await rcon.send([]);
  assert.deepEqual(await launch.startMatch(options), { ok: false });
  assert.equal(request({ type: 'finish', id: warmup.warmupId }).warmupReady, true);
  assert.equal(state.pendingMatch, null);
  assert.equal(serverStarts, 0);
  assert.equal(lockerPreparedFor, 0);

  state.fixtures[0].played = true;
  const play = handlers.get('play-match');
  const event = { sender: desktop.webContents };
  assert.deepEqual(await play(event, ['VIT']), { ok: true });
  assert.equal(serverStarts, 1);
  assert.deepEqual(match, { launcher: 'NoLaunch', cars: ['VIT'], serverPath: server });
  assert.equal(JSON.parse(fs.readFileSync(spec, 'utf8')).launcher, 'Epic');
  assert.equal(fs.readdirSync(root).some(file => file.startsWith('rlbot_match.json.')), false);

  serverRunning = false;
  assert.deepEqual(await play(event, ['NRG']), { ok: true });
  assert.equal(serverStarts, 2);
  assert.deepEqual(match.cars, ['NRG']);

  const drill = handlers.get('start-drill');
  assert.deepEqual(await drill(event,{ kind:'rings' }),{ ok:true });
  assert.equal(childOptions.at(-1).args.at(-1),'NoLaunch');
  assert.equal((await play(event,['during drill'])).ok,false);
  endDrill();
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(childOptions.at(-1).file,'tasklist.exe');
  assert.equal(stops,1);
  assert.equal(returns,1);
  assert.deepEqual(await drill(event,{ kind:'rings' }),{ ok:true });
  assert.deepEqual(await handlers.get('stop-drill')(event),{ ok:true });
  assert.equal(stops,2);
  assert.equal(returns,2);
  const rankedId = 700000001;
  league.setDayNote.rlcRankedPresentation = () => ({ id:rankedId });
  await rcon.send(['rlcareer_arm '+rankedId]);
  assert.ok(commandsSent.at(-1).includes('rlcareer_scorebug 0'));
  let rankedCompleted = true;
  league.setDayNote.rlcRankedCompleted = () => {
    const status = rankedCompleted;
    rankedCompleted = false;
    return status;
  };
  league.setDayNote.rlcRankedResult = () => ({ mode:1, players:[
    { local:true, rating:1345, previous:1337, tier:22, oldTier:21, title:'Supersonic Legend', name:'You' },
    { local:false, rating:1337, previous:1345, tier:21, oldTier:22, division:4, title:'Grand Champion III', name:'Bot' }
  ] });
  await rcon.send(['rcon_refresh_allowed','unreal_command "exit"']);
  assert.equal(returns,2);
  assert.equal(commandsSent.flat().filter(command => command === 'unreal_command "exit"').length, 0);
  assert.equal(cp.execFileSync('taskkill',['/F','/IM','RocketLeague.exe']),'');
  const resultFile = path.join(root,'data','rlcareermode','overhaul-ranked-result.tsv');
  assert.match(fs.readFileSync(resultFile,'utf8'), /\n1\t1345\t1337\t22\t21\t0\tSupersonic Legend\tYou\n/);
  await rcon.send(['rlcareer_arm 8']);
  assert.equal(fs.existsSync(resultFile),false);
  assert.ok(commandsSent.at(-1).includes('rlcareer_scorebug 1'));

  const data = path.join(root, 'data', 'rlcareermode');
  const phaseFile = path.join(data, 'overhaul-ranked-queue.tsv');
  const inventoryFile = path.join(data, 'overhaul-session.tsv');
  const phase = () => fs.existsSync(phaseFile) ? fs.readFileSync(phaseFile, 'utf8').trim().split('\t').at(-1) : '';
  async function waitFor(check) {
    const deadline = Date.now() + 7000;
    while (!check() && Date.now() < deadline) await new Promise(resolve => setTimeout(resolve, 20));
    assert.ok(check(), fs.readFileSync(path.join(root, 'overhaul-session.log'), 'utf8'));
  }
  const queueResults = [];
  let rankedSnapshotFailed = false;
  const renderer = { window:{
    __rlcCareerGarage:{ async snapshot() {
      return [['title', 'Career title', 1], ['shop-credits', 'Credits', 500]];
    } },
    __rlcNativeRankedSnapshot() {
      if (!rankedSnapshotFailed) {
        rankedSnapshotFailed = true;
        throw new Error('test ranked exporter failure');
      }
      return [['ranked-rating', 11, 21, 0, 1700]];
    }
  } };
  desktop.webContents.executeJavaScript = async script => {
    if (script.includes('__rlcNativeRankedQueue')) {
      assert.match(script, /\(2\)$/);
      assert.equal(phase(), 'searching');
      const result = await play(event, ['Career 2v2']);
      queueResults.push(result);
      return result;
    }
    return await vm.runInNewContext(script, renderer);
  };
  const command = (owner, id, action, index) => put('data/rlcareermode/overhaul-session-request.tsv',
    [owner, id, action, index].join('\t') + '\n');
  command(token, 1, 'ranked-queue', 2);
  await waitFor(() => phase() === 'ready');
  await waitFor(() => rankedSnapshotFailed);
  assert.match(fs.readFileSync(inventoryFile, 'utf8'), /title\tCareer title\t1\nshop-credits\tCredits\t500/);
  assert.deepEqual(match.cars, ['NRG']);
  command(token, 2, 'ranked-cancel', 0);
  await waitFor(() => queueResults.length === 1);
  assert.equal(queueResults[0].cancelled, true);
  assert.deepEqual(match.cars, ['NRG']);
  command(token, 3, 'ranked-queue', 2);
  await waitFor(() => phase() === 'ready');
  await waitFor(() => queueResults.length === 2);
  assert.deepEqual(queueResults[1], { ok:true });
  assert.deepEqual(match.cars, ['Career 2v2']);
  assert.equal(match.launcher, 'NoLaunch');
  assert.equal(phase(), 'idle');
  const completedStarts = serverStarts;

  // Rocket League can reach the native scoreboard without producing last_result.json on forfeit.
  league.setDayNote.rlcRankedMatch = () => ({ fixture:{ id:rankedId } });
  await rcon.send(['rlcareer_arm ' + rankedId]);
  const nativeSeq = Math.floor(Date.now() / 1000);
  const lastResult = put('data/rlcareermode/last_result.json',
    JSON.stringify({ matchId:'8', seq:nativeSeq, teamGoals:2, oppGoals:1 }));
  put('data/rlcareermode/match_state.json', JSON.stringify({ matchId:String(rankedId), seq:nativeSeq + 1 }));
  put('data/rlcareermode/overhaul-ranked-forfeit.tsv', [token,pid,rankedId,0,0].join('\t') + '\n');
  await waitFor(() => JSON.parse(fs.readFileSync(lastResult, 'utf8')).matchId === String(rankedId));
  const published = JSON.parse(fs.readFileSync(lastResult, 'utf8'));
  const relayed = JSON.parse(sessionFs.readFileSync(lastResult, 'utf8'));
  assert.ok(published.seq > nativeSeq + 1);
  assert.deepEqual([published.teamGoals,published.oppGoals], [0,0]);
  assert.deepEqual(relayed.rlcForfeit, { teamGoals:0, oppGoals:0 });
  assert.deepEqual([relayed.teamGoals,relayed.oppGoals,relayed.abandoned], [0,1,false]);
  rankedCompleted = true;
  await rcon.send(['rcon_refresh_allowed','unreal_command "exit"']);
  assert.match(fs.readFileSync(resultFile,'utf8'), /\n1\t1345\t1337\t/);

  pid = 456;
  serverRunning = false;
  assert.deepEqual(await play(event, ['unmanaged']), { ok: false });
  assert.equal(serverStarts, completedStarts);
  assert.deepEqual(status, ['normal mode']);
});
