'use strict';

function installCareerSession(electron, window, fs, path, cp, launch, rcon, league, pluginData, titleProbeData, nativeTitlesData, boards, discover, curtain, nativeRankedData) {
  if (window.__rlcCareerSession || typeof launch?.startGameVerbatim !== 'function' || !rcon?.send || !league?.setDayNote) return;
  const root = discover?.bakkesModDir?.();
  if (!root || typeof launch.startMatch !== 'function') return;
  window.__rlcCareerSession = true;
  const folder = path.join(root, 'data', 'rlcareermode');
  const active = path.join(folder, 'overhaul-session.tsv');
  const request = path.join(folder, 'overhaul-session-request.tsv');
  const rankedStatus = path.join(folder, 'overhaul-ranked-queue.tsv');
  const rankedRatings = path.join(folder, 'overhaul-ranked-ratings.tsv');
  const rankedResult = path.join(folder, 'overhaul-ranked-result.tsv');
  const rankedArm = path.join(folder, 'overhaul-ranked-arm.tsv');
  const rankedForfeit = path.join(folder, 'overhaul-ranked-forfeit.tsv');
  const token = process.env.RLC_INVENTORY_LAUNCH_TOKEN;
  const header = () => [token, message.replace(/[\t\r\n]/g, ' '), process.pid, sessionPid].join('\t') + '\n';
  let lastSnapshot;
  const options = { windowsHide: true, timeout: 7000 };
  const run = (command, args) => new Promise((resolve, reject) =>
    cp.execFile(command, args, options, (error, output) => error ? reject(error) : resolve(output.trim())));
  const ps = script => run('powershell.exe', ['-NoProfile', '-NonInteractive', '-Command', script]);
  const selectProcess = name => "$p = Get-Process | Where-Object ProcessName -eq '" +
    name + "' | Select-Object -First 1";
  const processId = async name => Number(await ps(selectProcess(name) +
    '; if ($p) { $p.Id }; exit 0'));
  const rlPid = () => processId('RocketLeague');
  const focus = async () => {
    const result = await ps(selectProcess('RocketLeague') +
      '; if ($p -and (New-Object -ComObject WScript.Shell).AppActivate($p.Id)) { "focused" }; exit 0');
    return result === 'focused';
  };
  const log = message => {
    try { fs.appendFileSync(path.join(electron.app.getPath('userData'), 'overhaul-session.log'), message + '\n'); }
    catch {}
  };
  const write = (file, data) => {
    fs.mkdirSync(folder, { recursive: true });
    const temp = file + '.' + token + '.tmp';
    fs.writeFileSync(temp, data, 'utf8');
    fs.renameSync(temp, file);
  };
  try { fs.rmSync(active, { force: true }); } catch {}
  try { fs.rmSync(rankedStatus, { force: true }); } catch {}
  try { fs.rmSync(rankedRatings, { force: true }); } catch {}
  try { fs.rmSync(rankedResult, { force: true }); } catch {}
  try { fs.rmSync(rankedArm, { force: true }); } catch {}
  try { fs.rmSync(rankedForfeit, { force: true }); } catch {}
  let sessionPid = 0;
  let warmup = null;
  let sessionRuntime = null;
  let preparingMatch = false;
  let closingUntil = 0;
  let rankedPid = 0;
  let nativeQueue = null;
  function rankedPhase(phase) {
    write(rankedStatus, [token, sessionPid, phase].join('\t') + '\n');
  }
  let scoreBugSuppressed = false;
  let busy = false;
  let lastCommand = '';
  let message = '';
  let seenAt = 0;
  let retainedDrill = null;
  let verifyRetainedDrill;
  const drillFolder = typeof electron.app.getAppPath === 'function'
    ? path.join(path.dirname(electron.app.getAppPath()), 'rlbot', 'drills') : null;
  const stagedDrillMaps = new Set();

  function prepareDrillMaps(executable) {
    if (!drillFolder || typeof executable !== 'string' || !path.isAbsolute(executable) ||
        !/^RocketLeague[.]exe$/i.test(path.basename(executable)) || stagedDrillMaps.has(executable)) return;
    const source = path.join(drillFolder,'map');
    if (!fs.existsSync(source)) return;
    const output = path.resolve(path.dirname(executable),'..','..','TAGame','CookedPCConsole','mods','rlcareer-drills');
    fs.mkdirSync(output,{ recursive:true });
    for (const entry of fs.readdirSync(source,{ withFileTypes:true })) {
      if (!entry.isFile() || !/[.](udk|upk)$/i.test(entry.name)) continue;
      const from = path.join(source,entry.name);
      const to = path.join(output,entry.name.replace(/[.]udk$/i,'.upk'));
      if (fs.existsSync(to) && fs.statSync(from).size === fs.statSync(to).size &&
          fs.readFileSync(from).equals(fs.readFileSync(to))) continue;
      fs.copyFileSync(from,to);
    }
    stagedDrillMaps.add(executable);
  }
  for (const [method, key] of [['launchSteamToMenu','exe'], ['launchEpicToMenu','expectedExe'], ['startGameVerbatim',null]]) {
    const original = launch[method];
    if (typeof original !== 'function') continue;
    launch[method] = function stageNativeDrills(options, ...args) {
      try { prepareDrillMaps(key ? options?.[key] : options); }
      catch (error) { log('Training maps before startup: ' + error.message); }
      return original.call(this,options,...args);
    };
  }

  if (typeof boards?.prepareForMatch === 'function') {
    const prepareBoards = boards.prepareForMatch;
    boards.prepareForMatch = function sessionBoards(...args) {
      // Swapping arena packages triggers a mandatory full game restart.
      if (sessionPid || warmup?.phase === 'running') return { changed: false, slug: null, rcon: [] };
      return prepareBoards.apply(this, args);
    };
  }
  function matchSpec(options) {
    try {
      return JSON.parse(fs.readFileSync(options.spec, 'utf8'));
    } catch { return null; }
  }

  function rememberRuntime(options, pid) {
    const server = matchSpec(options)?.serverPath;
    if ([options?.python, options?.script, server].every(file =>
        typeof file === 'string' && path.isAbsolute(file) && fs.existsSync(file)) &&
        /^RLBotServer[.]exe$/i.test(path.win32.basename(server))) {
      sessionRuntime = { pid, python: options.python, script: options.script, server, env: options.env };
    } else sessionRuntime = null;
  }

  async function prepareBotServer(runtime) {
    const code = [
      'import runpy, sys',
      'from pathlib import Path',
      'start = runpy.run_path(sys.argv[1])["start_server_ourselves"]',
      'start(Path(sys.argv[2]))'
    ].join('\n');
    // Use the native launcher's server-only path. It handles port selection
    // and readiness without sending a match configuration to Rocket League.
    await new Promise((resolve, reject) => {
      const child = cp.spawn(runtime.python, ['-c', code, runtime.script, runtime.server], {
        env: launch.gameEnv?.(runtime.env) ?? runtime.env,
        cwd: path.dirname(runtime.script), windowsHide: true, stdio: 'ignore'
      });
      const timeout = setTimeout(() => {
        child.kill();
        reject(new Error('RLBotServer did not become ready in time.'));
      }, 20000);
      child.once('error', error => { clearTimeout(timeout); reject(error); });
      child.once('exit', status => {
        clearTimeout(timeout);
        if (status === 0) resolve();
        else reject(new Error('The RLBot server could not start (exit ' + status + ').'));
      });
    });
  }

  const handlers = electron.ipcMain?._invokeHandlers;
  const nativePlay = handlers?.get?.('play-match');
  if (typeof nativePlay === 'function') {
    handlers.set('play-match', async function playInCareerSession(event, ...args) {
      if (event.sender !== window.webContents || warmup?.phase === 'running' ||
          !sessionRuntime || sessionRuntime.pid !== sessionPid)
        return nativePlay.call(this, event, ...args);
      if (retainedDrill) return { ok:false, error:'Finish the current training session first.' };
      if (preparingMatch) return { ok: false };
      preparingMatch = true;
      const runtime = sessionRuntime;
      const queue = nativeQueue;
      try {
        if (await rlPid() !== runtime.pid)
          return queue ? { ok:false, cancelled:true } : nativePlay.call(this, event, ...args);
        if (queue?.cancelled) return { ok:false, cancelled:true };
        await prepareBotServer(runtime);
        if (queue?.cancelled) return { ok:false, cancelled:true };
        log('RLBot server ready for retained Rocket League PID ' + runtime.pid);
        return nativePlay.call(this, event, ...args);
      } catch (error) {
        log('Match server preparation: ' + error.message);
        if (!window.isDestroyed()) void electron.dialog.showMessageBox(window, {
          message: 'Rocket League est toujours ouvert. Le serveur RLBot n’a pas pu démarrer.',
          detail: error.message
        });
        return { ok: false };
      } finally { preparingMatch = false; }
    });
  }

  const execFileSync = cp.execFileSync;
  cp.execFileSync = function retainCareerProcess(file, args, ...rest) {
    if (Date.now() < closingUntil && /^(?:taskkill)(?:\.exe)?$/i.test(path.win32.basename(String(file))) &&
        Array.isArray(args)) {
      if (args.join(' ').toLowerCase() === '/f /t /im rlbotserver.exe') return '';
      if (args.join(' ').toLowerCase() === '/f /im rocketleague.exe') return '';
    }
    return execFileSync.call(this, file, args, ...rest);
  };

  rcon.rlcSessionClose = async (sendMenu) => {
    if (!sessionPid || await rlPid().catch(() => 0) !== sessionPid) return false;
    if (await sendMenu() === false) return false;
    closingUntil = Date.now() + 35000;
    window.show();
    window.focus();
    log('Series ended; requested return to menu for PID ' + sessionPid);
    return true;
  };
  const send = rcon.send;
  const nativeDrill = handlers?.get?.('start-drill');
  const nativeStopDrill = handlers?.get?.('stop-drill');
  if (typeof nativeDrill === 'function' && typeof nativeStopDrill === 'function' &&
      cp.ChildProcess?.prototype?.spawn && drillFolder) {
    const { AsyncLocalStorage } = process.getBuiltinModule('async_hooks');
    const context = new AsyncLocalStorage();

    async function returnFromDrill(drill) {
      if (await rlPid().catch(() => 0) !== drill.pid || sessionPid !== drill.pid) return false;
      const setup = rcon.readConfig?.(path.join(root,'cfg','config.cfg'));
      if (!setup || await send.call(rcon,['rcon_refresh_allowed','unreal_command "disconnect"'],setup) === false)
        return false;
      log('Training returned to menu for Rocket League PID ' + drill.pid);
      return true;
    }
    verifyRetainedDrill = async () => {
      const drill = retainedDrill;
      if (!drill?.acceptedAt || drill.finishing || Date.now() - drill.acceptedAt < 3000) return;
      const running = await window.webContents.executeJavaScript('window.__rlcCareerGarage?.drillRunning()');
      if (running !== false || drill !== retainedDrill || drill.finishing) return;
      drill.finishing = true;
      try { await returnFromDrill(drill); }
      finally { if (drill === retainedDrill) retainedDrill = null; }
    };

    const spawn = cp.ChildProcess.prototype.spawn;
    cp.ChildProcess.prototype.spawn = function retainTrainingGame(options) {
      const drill = context.getStore();
      if (!drill || !Array.isArray(options?.args))
        return spawn.call(this,options);
      const args = options.args;
      const script = path.join(drillFolder,'start_drill.py');
      const rlTraining = args[1] && path.normalize(args[1]).toLowerCase() === path.normalize(script).toLowerCase();
      const launcher = args.indexOf('--launcher');
      if (rlTraining && drill === retainedDrill && drill.pid === sessionPid &&
          launcher > 1 && /^(Steam|Epic)$/.test(args[launcher + 1])) {
        const attached = args.slice();
        attached[launcher + 1] = 'NoLaunch';
        drill.started = true;
        return spawn.call(this,{ ...options, args:attached, windowsHide:true });
      }
      const executable = path.win32.basename(String(options.file));
      const isGameClose = /^taskkill(?:[.]exe)?$/i.test(executable) &&
        /^\/(?:f \/)?im rocketleague[.]exe$/i.test(args.slice(1).join(' '));
      if (!drill.started || !isGameClose) return spawn.call(this,options);
      if (!drill.finishing) {
        drill.finishing = true;
        void returnFromDrill(drill).catch(error => log('Training return: ' + error.message)).then(async () => {
          if (retainedDrill !== drill) return;
          try { await nativeStopDrill.call(drill.receiver,drill.event); }
          catch (error) { log('Training results: ' + error.message); }
          finally {
            if (retainedDrill === drill) retainedDrill = null;
            if (!window.isDestroyed()) { window.show(); window.focus(); }
          }
        });
      }
      const query = 'tasklist.exe';
      return spawn.call(this,{ ...options, file:query,
        args:[query,'/FI','IMAGENAME eq RocketLeague.exe','/NH'], windowsHide:true });
    };

    handlers.set('start-drill', async function startRetainedDrill(event,...args) {
      const runtime = sessionRuntime;
      if (event.sender !== window.webContents || !runtime || runtime.pid !== sessionPid ||
          await rlPid().catch(() => 0) !== runtime.pid) return nativeDrill.call(this,event,...args);
      if (retainedDrill || preparingMatch) return { ok:false, error:'A session is already starting.' };
      const drill = { pid:runtime.pid, receiver:this, event, started:false, finishing:false };
      retainedDrill = drill;
      let accepted = false;
      try {
        await prepareBotServer(runtime);
        if (drill.cancelled) return { ok:false, error:'Training launch was cancelled.' };
        const result = await context.run(drill,() => nativeDrill.call(this,event,...args));
        accepted = result?.ok === true && drill.started && !drill.cancelled;
        if (accepted) {
          drill.acceptedAt = Date.now();
          log('Native drill attached to retained Rocket League PID ' + drill.pid);
        }
        return result;
      } catch (error) {
        log('Training launch: ' + error.message);
        return { ok:false, error:error.message };
      } finally {
        if (!accepted && retainedDrill === drill) retainedDrill = null;
      }
    });
    handlers.set('stop-drill', async function stopRetainedDrill(event,...args) {
      const drill = retainedDrill;
      if (event.sender !== window.webContents || !drill) return nativeStopDrill.call(this,event,...args);
      try {
        const result = await nativeStopDrill.call(this,event,...args);
        if (drill.started) await returnFromDrill(drill).catch(error => log('Training return: ' + error.message));
        return result;
      } finally {
        if (retainedDrill === drill) retainedDrill = null;
      }
    });
    const cancelDrill = event => {
      const drill = retainedDrill;
      if (event.sender !== window.webContents || !drill || drill.cancelled) return;
      drill.cancelled = true;
      if (drill.started) {
        void returnFromDrill(drill).catch(error => log('Training cancel: ' + error.message)).finally(() => {
          if (retainedDrill === drill) retainedDrill = null;
        });
      }
    };
    electron.ipcMain.on?.('drill-cancel',cancelDrill);
    window.once('closed',() => electron.ipcMain.removeListener?.('drill-cancel',cancelDrill));
  }
  rcon.send = async function sessionMatchArm(commands, ...rest) {
    const job = warmup?.phase === 'running' ? warmup : null;
    const ending = commands?.length === 2 && commands[0] === 'rcon_refresh_allowed' &&
      commands[1] === 'unreal_command "exit"';
    if (ending && league.setDayNote.rlcRankedCompleted?.()) {
      closingUntil = Date.now() + 35000;
      const pid = await rlPid().catch(() => 0);
      if (pid && pid === (rankedPid || sessionPid)) {
        sessionPid = pid;
        const result = league.setDayNote.rlcRankedResult?.();
        if (result) {
          const clean = value => String(value ?? '').replace(/[\r\n\t]/g, ' ');
          const rows = result.players.map(player => [
            Number(player.local), player.rating, player.previous, player.tier, player.oldTier,
            player.division || 0, clean(player.title), clean(player.name)
          ].join('\t'));
          try { write(rankedResult, [[token,pid,result.mode,Date.now() + 45000].join('\t'),...rows].join('\n') + '\n'); }
          catch (error) { log('Native ranked result: ' + error.message); }
        }
        log('Ranked ended; retained native post-match screen in Rocket League PID ' + pid);
      }
      return true;
    }
    if (sessionPid && commands?.length === 1 && commands[0] === 'rlcareer_disarm' &&
        await rlPid().catch(() => 0) === sessionPid) {
      closingUntil = Date.now() + 35000;
      try {
        return await send.call(this, ['rlcareer_disarm', 'rcon_refresh_allowed', 'unreal_command "disconnect"'], ...rest);
      } catch (error) {
        log('Cancel Match: ' + error.message);
        throw error;
      }
    }
    const arm = commands?.find?.(command => typeof command === 'string' && /^rlcareer_arm /.test(command));
    if (arm) {
      for (const file of [rankedResult, rankedArm, rankedForfeit]) {
        try { fs.rmSync(file, { force: true }); } catch {}
      }
      closingUntil = 0;
      if (sessionPid) void focus().catch(() => {});
      const fixtureId = Number(arm.split(' ')[1]);
      const ranked = fixtureId === league.setDayNote.rlcRankedPresentation?.()?.id;
      if (ranked) {
        rankedPid = await rlPid().catch(() => 0);
        if (rankedPid) {
          try { write(rankedArm, [token, rankedPid, fixtureId, Date.now() + 7200000].join('\t') + '\n'); }
          catch (error) { log('Native ranked arm: ' + error.message); }
        }
        commands = [...commands,'rlcareer_scorebug 0'];
        scoreBugSuppressed = true;
      } else if (scoreBugSuppressed) {
        league.setDayNote.rlcRankedCompleted?.();
        commands = [...commands,'rlcareer_scorebug 1'];
        scoreBugSuppressed = false;
      }
    }
    const result = await send.call(this, commands, ...rest);
    if (job && Array.isArray(commands) && commands.length === 0 && result !== false) {
      job.menuPid = await rlPid().catch(() => 0);
      job.rconOptions = rest[0];
    }
    return result;
  };

  function installGarage() {
    const plugin = path.join(root, 'plugins', 'rlccareersession.dll');
    const probe = path.join(root, 'plugins', 'rlctitleprobe.dll');
    const nativeTitles = path.join(root, 'plugins', 'rlcnativetitles.dll');
    const cfg = path.join(root, 'cfg', 'plugins.cfg');
    const data = Buffer.from(pluginData, 'base64');
    if (!fs.existsSync(plugin) || !fs.readFileSync(plugin).equals(data)) fs.writeFileSync(plugin, data);
    if (!fs.existsSync(probe)) fs.writeFileSync(probe, Buffer.from(titleProbeData, 'base64'));
    const titlesDll = Buffer.from(nativeTitlesData, 'base64');
    if (!fs.existsSync(nativeTitles) || !fs.readFileSync(nativeTitles).equals(titlesDll)) {
      fs.writeFileSync(nativeTitles, titlesDll);
    }
    if (!/^\s*plugin load rlccareersession\s*$/im.test(fs.readFileSync(cfg, 'utf8'))) {
      fs.appendFileSync(cfg, '\r\nplugin load rlccareersession\r\n', 'utf8');
    }
    if (!/^\s*plugin load rlcnativetitles\s*$/im.test(fs.readFileSync(cfg, 'utf8'))) {
      fs.appendFileSync(cfg, '\r\nplugin load rlcnativetitles\r\n', 'utf8');
    }
  }

  try { installGarage(); }
  catch (error) { log('Career Garage installation: ' + error.message); }
  league.sideLineup?.rlcInstallCamera?.(folder);
  if (nativeRankedData) {
    try {
      const file = path.join(root, 'plugins', 'rlcnativeranked.dll');
      const bytes = Buffer.from(nativeRankedData, 'base64');
      if (!fs.existsSync(file) || !fs.readFileSync(file).equals(bytes)) fs.writeFileSync(file, bytes);
      const cfg = path.join(root, 'cfg', 'plugins.cfg');
      if (!/^\s*plugin load rlcnativeranked\s*$/im.test(fs.readFileSync(cfg, 'utf8')))
        fs.appendFileSync(cfg, '\r\nplugin load rlcnativeranked\r\n', 'utf8');
    } catch (error) { log('Native career ranked plugin installation: ' + error.message); }
  }

  function restoreLaunchState(job) {
    if (job.restored) return;
    for (const key of Object.keys(job.state)) {
      if (!Object.hasOwn(job.baseline, key)) delete job.state[key];
    }
    Object.assign(job.state, job.baseline);
    job.restored = true;
    try { curtain?.lower?.(path.join(folder, 'curtain')); } catch {}
  }

  for (const method of ['startMatch', 'startMatchWithEpicLogRecovery']) {
    const start = launch[method];
    if (typeof start !== 'function') continue;
    launch[method] = async function retainNativeMatch(...args) {
      const job = warmup?.phase === 'running' && warmup.state.pendingMatch === warmup.fixtureId ? warmup : null;
      if (job) {
        try {
          if (!job.menuPid || await rlPid() !== job.menuPid) {
            throw new Error('Le Hub n’a pas confirmé BakkesMod au menu. Aucun match n’a été lancé.');
          }
          sessionPid = job.menuPid;
          rememberRuntime(args[0], sessionPid);
          if (typeof nativePlay !== 'function' && sessionRuntime) await prepareBotServer(sessionRuntime);
          write(active, header());
          try {
            await send.call(rcon, ['plugin load rlccareersession', 'plugin load rlcnativetitles'], job.rconOptions);
            if (nativeRankedData) await send.call(rcon, ['plugin load rlcnativeranked'], job.rconOptions);
          } catch (error) {
            log('Career Garage activation: ' + error.message);
          }
          job.ready = true;
          log('Native menu retained before arena load, Rocket League PID ' + sessionPid);
        } catch (error) {
          sessionRuntime = null;
          sessionPid = 0;
          job.error = error.message;
          log('Native menu handoff: ' + job.error);
        } finally {
          restoreLaunchState(job);
          job.phase = 'finished';
        }
        // The native flow checks pendingMatch after this boundary. Clearing it
        // makes it return before arming tracking or preparing an arena.
        return { ok: false };
      }
      const options = args[0];
      const spec = matchSpec(options);
      const retained = sessionPid && sessionRuntime?.pid === sessionPid &&
        await rlPid().catch(() => 0) === sessionPid;
      if (spec && (retained || spec.launcher === 'NoLaunch') && rcon.rlcPrepareLocker && rcon.readConfig) {
        try {
          const config = rcon.readConfig(path.join(root, 'cfg', 'config.cfg'));
          if (await rcon.rlcPrepareLocker({ ...config, timeoutMs: 3000 })) {
            log('Career Locker sent before the RLBot arena loads');
          }
        } catch (error) {
          log('Career Locker before arena: ' + (error.code || error.message));
        }
      }
      let tempSpec;
      let result;
      try {
        if (nativeQueue && league.setDayNote.rlcRankedPresentation?.()) {
          const queue = nativeQueue;
          if (!retained || !spec || queue.cancelled) return { ok:false, cancelled:true };
          rankedPhase('ready');
          await new Promise(resolve => setTimeout(resolve, 4000));
          if (queue.cancelled || queue.pid !== sessionPid || await rlPid().catch(() => 0) !== queue.pid)
            return { ok:false, cancelled:true };
        }
        if (retained && spec && spec.launcher !== 'NoLaunch') {
          // Keep the new fixture and roster from the Hub, but attach its
          // match to the game this Hub has already launched.
          tempSpec = options.spec + '.' + process.getBuiltinModule('crypto').randomUUID() + '.json';
          fs.writeFileSync(tempSpec, JSON.stringify({ ...spec, launcher: 'NoLaunch' }), { flag: 'wx' });
          args[0] = { ...options, spec: tempSpec };
        }
        result = await start.apply(this, args);
        if (nativeQueue) rankedPhase('idle');
      } finally {
        if (tempSpec) fs.rmSync(tempSpec, { force: true });
      }
      if (result?.ok) {
        const pid = await rlPid().catch(() => 0);
        if (pid) {
          sessionPid = pid;
          rememberRuntime(options, pid);
          log('Adopted Hub-launched offline match, Rocket League PID ' + pid);
        }
      }
      return result;
    };
  }

  async function switchToGame() {
    const existing = await rlPid();
    if (!existing || existing !== sessionPid) {
      throw new Error('Utilise Start RL pour lancer une première série via le Hub. Switch to RL réutilisera cette session.');
    }
    closingUntil = 0;
    if (!await focus()) throw new Error('Passe sur Rocket League avec Alt+Tab.');
  }

  const originalNote = league.setDayNote;
  const saves = path.join(electron.app.getPath('userData'), 'saves');
  const noSave = data => ({ ok: false, ...data });
  const fileResult = path.join(folder, 'last_result.json');
  const fileMatch = path.join(folder, 'match_state.json');
  const readFileSync = fs.readFileSync;
  const readResultFile = file => {
    try { return JSON.parse(readFileSync.call(fs, file, 'utf8')); } catch { return null; }
  };
  const hasScore = report => [report?.teamGoals, report?.oppGoals]
    .every(value => Number.isSafeInteger(value) && value >= 0);
  function readForfeit(fixture) {
    if (!rankedPid || !fixture) return null;
    try {
      const [owner,pid,id,teamGoals,oppGoals] = readFileSync.call(fs, rankedForfeit, 'utf8').trim().split('\t');
      if (owner !== token || pid !== String(rankedPid) || id !== String(fixture.id)) return null;
      return /^\d+$/.test(teamGoals ?? '') && /^\d+$/.test(oppGoals ?? '')
        ? { teamGoals:Number(teamGoals), oppGoals:Number(oppGoals) } : {};
    } catch { return null; }
  }
  function publishForfeitResult() {
    const fixture = league.setDayNote.rlcRankedMatch?.()?.fixture;
    if (!fixture || sessionPid !== rankedPid) return;
    const scores = readForfeit(fixture);
    if (!hasScore(scores)) return;
    const current = readResultFile(fileResult);
    if (String(current?.matchId) === String(fixture.id) && !current.estimated && hasScore(current)) return;
    const match = readResultFile(fileMatch);
    const matchSeq = String(match?.matchId) === String(fixture.id) ? match.seq : 0;
    const seq = Math.max(Math.floor(Date.now() / 1000), ...[matchSeq, current?.seq]
      .filter(Number.isSafeInteger).map(value => value + 1));
    write(fileResult, JSON.stringify({ matchId:String(fixture.id), seq, ...scores, players:[], spectating:false }));
    log('Published confirmed native ranked forfeit result for fixture ' + fixture.id);
  }
  fs.readFileSync = function rankedOutcome(file, ...args) {
    const output = readFileSync.call(this,file,...args);
    const fixture = file === fileResult ? league.setDayNote.rlcRankedPresentation?.() : null;
    if (fixture) {
      try {
        const report = JSON.parse(output);
        if (!report.estimated && String(report.matchId) === String(fixture.id) &&
            hasScore(report)) {
          const forfeit = readForfeit(fixture);
          if (forfeit) {
            const { teamGoals, oppGoals } = hasScore(forfeit) ? forfeit : report;
            // Hub rejects draws before calling the career engine. Carry the real
            // score separately and pass its result watcher a non-tied score.
            const adjusted = JSON.stringify({ ...report, abandoned:false, teamGoals,
              oppGoals:teamGoals === oppGoals ? oppGoals + 1 : oppGoals,
              rlcForfeit:{ teamGoals, oppGoals } });
            return Buffer.isBuffer(output) ? Buffer.from(adjusted) : adjusted;
          }
        }
        if (report.abandoned === true) league.setDayNote.rlcRankedAbandon?.(report);
      } catch { /* Let the Hub handle malformed native results. */ }
    }
    return output;
  };
  const writeFileSync = fs.writeFileSync;
  const renameSync = fs.renameSync;
  const copyFileSync = fs.copyFileSync;
  fs.writeFileSync = function holdCareerSave(file, text, ...args) {
    if (warmup?.phase === 'running' && file === warmup.file + '.tmp' && typeof text === 'string') {
      warmup.suppressed = true;
      return;
    }
    return writeFileSync.call(this, file, text, ...args);
  };
  fs.renameSync = function holdCareerRename(from, to, ...args) {
    if (warmup?.suppressed && from === warmup.file + '.tmp' && to === warmup.file) return;
    return renameSync.call(this, from, to, ...args);
  };
  fs.copyFileSync = function holdCareerBackup(from, to, ...args) {
    if (warmup?.suppressed && from === warmup.file && to === warmup.file + '.bak') return;
    return copyFileSync.call(this, from, to, ...args);
  };
  league.setDayNote = function sessionNote(state, day, text) {
    if (day !== 'rlc-session/v1') return originalNote.apply(this, arguments);
    if (text === 'switch') {
      if (!busy && state && state.pendingMatch == null) startSwitch();
      return noSave({});
    }
    let request;
    try { request = JSON.parse(text); } catch { return noSave({}); }
    if (request.type === 'prepare') {
      if (warmup || !state || state.pendingMatch != null || sessionPid ||
          !/^[a-z0-9_-]{1,100}$/i.test(request.saveId || '') ||
          !Number.isSafeInteger(request.fixtureId)) return noSave({ warmupError: 'The career is not ready for startup.' });
      try {
        const file = path.join(saves, request.saveId + '.json');
        if (!fs.existsSync(file)) return noSave({ warmupError: 'Save the current career first.' });
        const template = state.fixtures.find(fixture => fixture.id === request.fixtureId && !fixture.played);
        if (!template) return noSave({ warmupError: 'No playable fixture is available to prepare RLBot.' });
        const baseline = JSON.parse(JSON.stringify(state));
        const fixtureId = Math.max(0, ...state.fixtures.map(fixture => Number(fixture.id) || 0)) + 1;
        const id = process.getBuiltinModule('crypto').randomUUID();
        warmup = { id, file, fixtureId, state, baseline, phase: 'running', menuPid: 0, ready: false };
        state.fixtures.push({ ...structuredClone(template), id: fixtureId, bestOf: 1, games: [], played: false });
        return noSave({ warmupId: id, fixtureId });
      } catch (error) {
        if (warmup) restoreLaunchState(warmup);
        warmup = null;
        return noSave({ warmupError: error.message });
      }
    }
    if (!warmup || request.id !== warmup.id) return noSave({});
    if (request.type === 'status') return noSave({ warmupFinished: warmup.phase === 'finished' });
    if (request.type === 'finish') {
      const job = warmup;
      restoreLaunchState(job);
      warmup = null;
      return noSave({ warmupReady: job.ready,
        warmupError: job.ready ? '' : job.error || 'Le Hub n’a pas atteint le lancement RLBot.' });
    }
    return noSave({});
  };
  Object.assign(league.setDayNote, originalNote);
  function startSwitch() {
    busy = true;
    void switchToGame().then(() => { message = ''; }, error => {
      message = error.message;
      log(message);
    }).finally(() => {
      busy = false;
      if (message && !window.isDestroyed()) void electron.dialog.showMessageBox(window, { message });
    });
  }

  let nextSessionCheck = 0;
  let lastRunning;
  let catalogueStamp = '';
  let zenSnapshotStatus = '';
  let lastRankedRatings = '';
  const timer = setInterval(async () => {
    if (window.isDestroyed() || seenAt) return;
    seenAt = Date.now();
    try {
      if (sessionPid && seenAt >= nextSessionCheck) {
        nextSessionCheck = seenAt + 2400;
        const current = await rlPid().catch(() => null);
        if (current !== null && current !== sessionPid) {
          sessionPid = 0;
          sessionRuntime = null;
          retainedDrill = null;
          lastSnapshot = undefined;
          fs.rmSync(active, { force: true });
        }
      }
      if (lastRunning !== !!sessionPid) {
        await window.webContents.executeJavaScript('window.__rlcSetRocketLeagueRunning?.(' + !!sessionPid + ')');
        lastRunning = !!sessionPid;
      }
      if (!sessionPid) return;
      publishForfeitResult();
      await verifyRetainedDrill?.();
      const catalogues = ['overhaul-tournament-titles.tsv', 'overhaul-case-catalog.tsv', 'overhaul-case-loot.tsv'];
      const currentStamp = catalogues.map(file => fs.statSync(path.join(folder, file),
        { throwIfNoEntry: false })?.mtimeMs || 0).join(':');
      if (catalogueStamp !== currentStamp) {
        const refreshed = await window.webContents.executeJavaScript('window.__rlcRefreshCareerInventory?.()');
        if (refreshed) catalogueStamp = currentStamp;
      }
      const stat = fs.statSync(request, { throwIfNoEntry: false });
      if (stat?.size > 0 && stat.size < 256) {
        const raw = fs.readFileSync(request, 'utf8').trim();
        if (raw !== lastCommand) {
          lastCommand = raw;
          const [owner, id, action, index, favorite] = raw.split('\t');
          if (owner === token && /^\d+$/.test(id)) {
            if (action === 'hub') {
              if (window.isMinimized()) window.restore();
              window.show();
              window.moveTop();
              window.focus();
              if (!window.isFocused()) {
                const result = await ps('(New-Object -ComObject WScript.Shell).AppActivate(' + process.pid + ')');
                if (result !== 'True') log('Switch to Hub: Windows did not grant focus.');
              }
            }
            else if (action === 'ranked-cancel' && nativeQueue) {
              nativeQueue.cancelled = true;
              rankedPhase('idle');
              log('Native career ranked cancelled');
            }
            else if (action === 'ranked-queue' && /^[123]$/.test(index) && !nativeQueue) {
              if (!sessionRuntime || sessionRuntime.pid !== sessionPid) {
                rankedPhase('idle');
              } else {
                const queue = nativeQueue = { pid:sessionPid, cancelled:false };
                rankedPhase('searching');
                log('Native career ranked queued ' + index + 'v' + index + ' on PID ' + sessionPid);
                void window.webContents.executeJavaScript('window.__rlcNativeRankedQueue?.(' + Number(index) + ')')
                  .then(started => { if (!started && !queue.cancelled) log('Native career ranked returned without a match'); })
                  .catch(error => log('Native career ranked: ' + error.message))
                  .finally(() => {
                    if (nativeQueue !== queue) return;
                    nativeQueue = null;
                    try { if (!window.isDestroyed()) rankedPhase('idle'); }
                    catch (error) { log('Native career ranked state: ' + error.message); }
                  });
              }
            }
            else if (['title','title-key','equip','case','open-container','open-container-native','preset','receipt','receipt-batch','equip-receipt','favorite','shop-credits','shop-buy','accept-friend','decline-friend'].includes(action) && /^\d+$/.test(index || '')) {
              const numbered = action.startsWith('open-container') || action.startsWith('shop-');
              const bulk = action === 'shop-buy' && /^(\d+):(\d{1,2})$/.exec(favorite || '');
              const argument = bulk ? { revision: Number(bulk[1]), quantity: Number(bulk[2]) } :
                numbered ? Number(favorite) : action === 'title-key' ? favorite : favorite === '1';
              const payload = JSON.stringify([action, Number(index), argument]);
              const result = await window.webContents.executeJavaScript('window.__rlcCareerGarage?.dispatch(...' + payload + ')');
              message = result || '';
              if (action === 'open-container-native')
                log(message ? 'Open Drop rejected: ' + message : 'Open Drop accepted by the career inventory');
              if (action === 'shop-buy')
                log(message ? 'Career shop purchase rejected: ' + message : 'Career shop purchase saved');
            }
          }
        }
      }
      const snapshot = await window.webContents.executeJavaScript('window.__rlcCareerGarage?.snapshot() ?? []');
      const zenRequest = snapshot.find(row => row[0] === 'friend-request' && row[2] === 'zen');
      const zenFriend = snapshot.some(row => row[0] === 'career-friend' && row[2] === 'zen');
      const zenStatus = zenRequest ? 'pending revision ' + zenRequest[3] : zenFriend ? 'accepted' : 'absent';
      if (zenStatus !== zenSnapshotStatus) {
        log('Career social snapshot: Zen ' + zenStatus);
        zenSnapshotStatus = zenStatus;
      }
      const lines = JSON.stringify([sessionPid, message, snapshot]);
      if (lines !== lastSnapshot || !fs.existsSync(active)) {
        const line = row => row.map(value => String(value ?? '').replace(/[\t\r\n]/g, ' ')).join('\t');
        write(active, header() + snapshot.map(line).join('\n') + '\n');
        lastSnapshot = lines;
      }
      if (nativeRankedData) {
        try {
          const rows = await window.webContents.executeJavaScript('window.__rlcNativeRankedSnapshot?.() ?? []');
          const data = [token + '\t' + sessionPid, ...rows.map(row => row.join('\t'))].join('\n') + '\n';
          if (data !== lastRankedRatings || !fs.existsSync(rankedRatings)) {
            write(rankedRatings, data);
            lastRankedRatings = data;
          }
        } catch (error) { log('Native career ranked ratings: ' + error.message); }
      }
    } catch (error) {
      if (!window.isDestroyed()) log(String(error.message));
    } finally { seenAt = 0; }
  }, 700);
  timer.unref();
  window.once('closed', () => {
    clearInterval(timer);
    if (nativeQueue) nativeQueue.cancelled = true;
    for (const file of [active, request, rankedStatus, rankedRatings, rankedResult, rankedArm, rankedForfeit]) {
      try { fs.rmSync(file, { force: true }); } catch {}
    }
  });
}

module.exports = { installCareerSession };
