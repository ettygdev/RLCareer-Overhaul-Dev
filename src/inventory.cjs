'use strict';

function installInventoryEngine(engine, locker, titles, rcon, fs, path, loadThumbnails, titleCatalog, shopDefaults) {
  if (!engine?.setDayNote || !engine.matchTitleLines || !engine.sideLineup || !engine.teamById ||
      !locker?.encode || !titles?.choices || !rcon?.send) return 'waiting-engine';
  if (engine.setDayNote.rlcInventory) return 'already-installed';

  const prices = { decal: 350, wheels: 450, boost: 500, antenna: 100, topper: 180,
    finish: 140, accent: 140, engine: 180, trail: 250, goal: 750, anthem: 200 };
  const maxDropPurchaseQuantity = 99;
  const price = (slot, id) => slot === 'boost' && id === 32 ? 2400 : prices[slot];
  const record = state => state.rlcInventory ||= {
    owned: {}, active: 0,
    presets: Array.from({ length: 3 }, (_, i) => ({ name: 'Preset ' + (i + 1), items: {}, colors: {}, title: null }))
  };
  const tournamentTitle = value => typeof value === 'string' && /^(?:id:)?AutoTour_/i.test(value);
  function clearTournamentTitles(inventory, allowed) {
    for (const preset of inventory?.presets || []) {
      if (tournamentTitle(preset.title) && !allowed?.has(preset.title)) preset.title = null;
    }
  }
  const nativeChoices = titles.choices;
  titles.choices = function careerTitleChoices(player) {
    const standard = nativeChoices.apply(this, arguments) || [];
    const wins = new Set(standard.filter(title=>title.kind==='worlds_champion' && title.year).map(title=>title.year));
    const awards = [2,3].filter(count=>wins.size>=count).map(count=>({
      key:'rlc:worlds:'+count,
      id:'RLCS_2026_World_Champion',
      display:count===2?'Two-Time RLCS World Champion':'Three-Time RLCS World Champion',
      french:count===2?'Double champion du monde RLCS':'Triple champion du monde RLCS'
    }));
    return [...awards,...standard];
  };
  const starters = titleCatalog.starters.map(title => ({ ...title, key: 'id:' + title.id }));
  function nativeTournamentChoices() {
    if (!process.env.APPDATA) return [];
    try {
      const file = path.join(process.env.APPDATA, 'bakkesmod', 'bakkesmod', 'data', 'rlcareermode', 'overhaul-tournament-titles.tsv');
      const input = fs.readFileSync(file, 'utf8');
      if (input.length > 65536) return [];
      return input.split(/\r?\n/).flatMap(line => {
        const [id, display, ink, halo] = line.split('\t');
        if (!/^AutoTour_\d+_(?:SuperSonicLegend|GrandChampion)_\d+$/i.test(id) ||
            !display || display.length > 256 || !/^\d{1,8}$/.test(ink) || !/^\d{1,8}$/.test(halo) ||
            Number(ink) > 0xFFFFFF || Number(halo) > 0xFFFFFF) return [];
        const color = Number(ink).toString(16).padStart(6, '0');
        const glow = Number(halo) ? Number(halo).toString(16).padStart(6, '0') : undefined;
        return [{ id, key: 'id:' + id, display, group: 'tournament', color, glow }];
      });
    } catch { return []; }
  }
  // Stable product IDs from Rocket League's catalogue, including the unlocked
  // variants of the legacy event crates.
  const excludedContainerIds = new Set([
    1009, 1429, 1523, 1553, 1631, 1632, 1843, 1872, 2444, 2445, 2486, 2487,
    2521, 2522, 2697, 2730, 2731, 2897, 3009, 3010, 3011, 3262, 3457, 3458,
    4263, 4460, 4735, 4953, 5144, 5610, 5765, 5905, 6235, 6817, 7076, 7173, 7633,
    5895, 5903, 5904, 6128, 6832, 7174, 7698, 7876, 8457, 8810, 9100, 9330,
    9739, 10224, 10652, 10899, 11248, 11529, 11567, 11568, 12369, 12515, 12688, 12915
  ]);
  const excludedContainer = (id, label) => excludedContainerIds.has(id) ||
    (typeof label === 'string' && /^accolade\b/i.test(label.trim()));
  const dropShop = [
    [5302, 'Sport Drop', 100], [5301, 'Special Drop', 200], [5303, 'Deluxe Drop', 300],
    [5300, 'Import Drop', 500], [5299, 'Exotic Drop', 800], [5298, 'Black Market Drop', 1200]
  ].map(([id, label, cost], index) => {
    const rarity = index + 1;
    const tiers = Array.from({ length: Math.min(3, 7 - rarity) }, (_, offset) => rarity + offset);
    return { id, label, cost, tiers };
  });
  const shopDropById = new Map(dropShop.map(drop => [drop.id, drop]));
  const shopDropRewards = [
    ['topper', 1, [233, 235, 239, 240, 242, 243, 742, 743, 745, 748, 789, 2464]],
    ['decal', 2, [1048, 1102, 1130, 1442, 1453, 1456, 1520, 1532, 1545, 1562, 1593]],
    ['wheels', 3, [1423, 1945, 1950, 2819]], ['boost', 3, [45, 62, 405, 1093]], ['decal', 3, [1052, 1079, 1131, 1561]],
    ['body', 4, [1018, 1159, 1295, 1416, 1568, 4284]], ['boost', 4, [1092, 1542, 1552, 1584, 2837, 2899, 2904, 3331]],
    ['wheels', 5, [517, 731, 820, 1580, 1625, 1627, 1661, 2614]],
    ['decal', 6, [1435, 1437, 1438, 1578, 2966, 3239, 4989]], ['goal', 6, [2044, 2355]],
  ];
  const hasContainerHash = entry => Number.isSafeInteger(entry?.hash) && entry.hash > 0 && entry.hash <= 0xFFFFFFFF;
  function readSessionContainers() {
    if (process.env.RLC_SESSION_TEST !== '1' || !process.env.APPDATA) return null;
    try {
      const file = path.join(process.env.APPDATA, 'bakkesmod', 'bakkesmod', 'data', 'rlcareermode',
        'overhaul-case-catalog.tsv');
      const input = fs.readFileSync(file, 'utf8');
      if (input.length > 512000) return null;
      const catalog = new Map();
      for (const line of input.split(/\r?\n/)) {
        const [id, label, hash, extra] = line.split('\t');
        if (extra !== undefined || !/^\d{1,8}$/.test(id) || Number(id) <= 0 || !label || label.length > 240 ||
            (hash !== undefined && (!/^\d{1,10}$/.test(hash) || Number(hash) > 0xFFFFFFFF)))
          continue;
        catalog.set(Number(id), { id: Number(id), label, quantity: 1, ...(hash ? { hash: Number(hash) } : {}) });
      }
      return catalog.size && catalog.size <= 2500
        ? Array.from(catalog.values())
          .filter(entry => !excludedContainer(entry.id, entry.label))
          .sort((a, b) => a.label.localeCompare(b.label) || a.id - b.id)
        : null;
    } catch { return null; }
  }
  function catalogueRewards(groups) {
    const catalogue = locker.items?.() || {};
    const products = new Map();
    let complete = true;
    for (const [slot, quality, ids] of groups) {
      const byId = new Map((catalogue[slot] || []).map(([id, name]) => [id, name]));
      for (const product of ids) {
        const label = byId.get(product);
        if (!label || products.has(product)) {
          complete = false;
          continue;
        }
        products.set(product, { key: (slot === 'body' ? 'loot' : slot) + ':' + product, product, quality, label });
      }
    }
    return { products, complete };
  }
  function goldenEgg18Pool() {
    // The original Golden Egg draws from Champions 1-4. The fallback covers
    // the base products; a native table, when available, takes priority.
    const groups = [
      ['decal', 2, [1130,1102,1453,1048,1456,1059,1087,1442,1455,1458,
        1520,1527,1534,1532,1501,1544,1545,1546,1562,1593]],
      ['decal', 3, [1131,1096,1047,1062,1079,1449,1522,1052,1104,1099,1443,1561]],
      ['wheels', 3, [1423,1502,1565]],
      ['boost', 3, [1093]],
      ['body', 4, [1018,1295,1159,1300,1416,1568]],
      ['boost', 4, [1158,1092,1551,1542,1584]],
      ['wheels', 4, [1564]],
      ['wheels', 5, [517,820,731,818,819,822,1580,1581]],
      ['decal', 6, [1438,1437,1436,1435,1577,1578]]
    ];
    return catalogueRewards(groups);
  }
  function readContainerLoot() {
    const pools = new Map();
    if (process.env.RLC_SESSION_TEST !== '1' || !process.env.APPDATA) return pools;
    try {
      const file = path.join(process.env.APPDATA, 'bakkesmod', 'bakkesmod', 'data', 'rlcareermode',
        'overhaul-case-loot.tsv');
      const input = fs.readFileSync(file, 'utf8');
      const slots = new Map(locker.SLOTS.map(slot => [slot.index, slot.key]));
      for (const line of input.length <= 2_000_000 ? input.split(/\r?\n/) : []) {
        const [rawCase, rawProduct, rawQuality, rawSlot, label, extra] = line.split('\t');
        if (extra !== undefined || !/^\d{1,8}$/.test(rawCase) || !/^\d{1,8}$/.test(rawProduct) ||
            !/^[0-9]$/.test(rawQuality) || !/^\d{1,2}$/.test(rawSlot) || !label || label.length > 240) continue;
        const [id, product, quality, slot] = [rawCase, rawProduct, rawQuality, rawSlot].map(Number);
        if (id <= 0 || product <= 0 || id === product || slot === 11 || shopDropById.has(product) ||
            shopDropById.has(id)) continue;
        if (!pools.has(id)) pools.set(id, new Map());
        pools.get(id).set(product, { key: (slots.get(slot) || 'loot') + ':' + product, product, quality, label });
      }
    } catch { /* The offline session may have no native drop table. */ }
    const champions = goldenEgg18Pool();
    if (champions.complete && !pools.has(3049)) pools.set(3049, champions.products);
    const { products } = catalogueRewards(shopDropRewards);
    for (const drop of dropShop) {
      const entries = [...products].filter(([, item]) => drop.tiers.includes(item.quality));
      if (entries.length) pools.set(drop.id, new Map(entries));
    }
    return pools;
  }
  // Career weights. Psyonix's historical five rarity weights are the starting
  // point. Extra tiers use local weights and unavailable tiers are omitted.
  const rarityWeights = [65, 65, 55, 28, 12, 4, 1, 1, 1, 1];
  function drawContainerReward(pool) {
    const tiers = new Map();
    for (const reward of pool.values()) {
      if (!tiers.has(reward.quality)) tiers.set(reward.quality, []);
      tiers.get(reward.quality).push(reward);
    }
    let roll = Math.random() * Array.from(tiers.keys()).reduce((sum, quality) => sum + rarityWeights[quality], 0);
    for (const [quality, rewards] of tiers) {
      roll -= rarityWeights[quality];
      if (roll < 0) return rewards[Math.floor(Math.random() * rewards.length)];
    }
    return null;
  }
  const earned = state => titles.choices(engine.playerById(state, state.userPlayerId)) || [];
  const savedTournamentChoices = state => (Array.isArray(state.rlcInventory?.tournamentTitles)
    ? state.rlcInventory.tournamentTitles : []).flatMap(entry => {
      const { id, display, color, glow } = entry || {};
      if (typeof id !== 'string' || !/^AutoTour_\d+_(?:SuperSonicLegend|GrandChampion)_[12]$/i.test(id) ||
          typeof display !== 'string' || !display || display.length > 256) return [];
      const hex = value => typeof value === 'string' && /^[0-9a-f]{6}$/i.test(value) ? value : undefined;
      return [{ id, key: 'id:' + id, display, group: 'tournament', color: hex(color), glow: hex(glow) }];
    });
  const tournamentCatalog = state => {
    const owned = savedTournamentChoices(state);
    const native = new Map(nativeTournamentChoices().map(title => [title.id.toLowerCase(), title]));
    return owned.map(title => {
      const definition = native.get(title.id.toLowerCase());
      return definition ? { ...definition, key: title.key } : title;
    });
  };
  const tournamentAwards = state => new Set([...savedTournamentChoices(state), ...earned(state)]
    .filter(title => tournamentTitle(title.id) && title.kind !== 'catalog')
    .map(title => title.key));
  const choices = state => [...new Map([
    ...starters, ...earned(state).filter(title => !tournamentTitle(title.id) || title.kind !== 'catalog')
      .map(title => ({ ...title, group: 'earned' })), ...tournamentCatalog(state)
  ].map(title => [title.key, title])).values()];
  const fundsOf = state => {
    if (engine.isPlayerCareer?.(state)) {
      return { personal: true, balance: Number.isFinite(state.wallet?.balance) ? state.wallet.balance : 0 };
    }
    const club = engine.teamById(state,state.userTeamId);
    return Number.isFinite(club?.budget) ? { personal:false, balance:club.budget, club } : null;
  };
  const fail = (en, fr) => ({ ok: false, error: en, inventoryFrench: fr });
  const insufficientFunds = funds => funds?.personal
    ? fail('Insufficient personal funds.', 'Solde personnel insuffisant.')
    : fail('Insufficient club budget.', 'Budget du club insuffisant.');
  const creditPack = { amount: 1000, budgetCost: 1000 };
  const shopDay = 86400;
  const excludedShopIds = new Set([32]);
  // These widely available variants are included in the offline catalogue.
  const shopPaints = new Map([
    [1580, [1, 2, 4, 5, 7, 8, 9, 10, 11, 12, 13]], // Zomba
    [4284, [1, 2, 4, 5, 7, 8, 9, 10, 11, 12, 13]], // Fennec
    [1950, [1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13]], // Yuzo
    [62, [1, 2, 4, 5, 7, 8, 9, 11, 12, 13]], // Sparkles
  ]);
  function crateRewardPaints(product) {
    try {
      const file = path.join(process.env.APPDATA, 'bakkesmod', 'bakkesmod', 'data', 'rlcareermode',
        'overhaul-case-paints.tsv');
      const input = fs.readFileSync(file, 'utf8');
      if (input.length && input.length <= 1_000_000) {
        const prefix = product + '\t';
        const colors = input.split(/\r?\n/).find(line => line.startsWith(prefix));
        return [...new Set((colors?.slice(prefix.length).split(',') || []).map(Number))]
          .filter(paint => Number.isInteger(paint) && paint >= 1 && paint <= 13 && locker.PAINTS[paint]);
      }
    } catch { /* Catalogue flags arrive with the local Rocket League session. */ }
    return shopPaints.get(product) || [];
  }
  const shopPrices = { ...prices, body: 800 };
  let shopPool;
  const shopDirectory = () => process.env.LOCALAPPDATA && path.join(process.env.LOCALAPPDATA, 'RLCareer-Overhaul');
  let shopConfigText;
  let shopConfig = [];
  function resolveShopOffer(slot, id, paint = 0, cost = shopPrices[slot]) {
    if (!Object.hasOwn(shopPrices, slot) || !Number.isInteger(id) || id < 1 || id > 65535 ||
        !Number.isInteger(paint) || paint < 0 || (paint && (!locker.PAINTS[paint] || !shopPaints.get(id)?.includes(paint))) ||
        !Number.isInteger(cost) || cost < 1 || cost > 10000 || excludedShopIds.has(id)) return null;
    const list = slot === 'body' ? slot : locker.SLOT_BY_KEY[slot]?.list;
    const item = list && locker.itemIn(list, id);
    if (!item || /alpha reward|beta reward|gold rush|goldstone|gold cap|gold nugget|white hat|rocket league champion|season \d+ reward|^default$/i.test(item[1])) return null;
    const baseKey = (slot === 'body' ? 'loot' : slot) + ':' + id;
    return { slot, id, paint, cost, baseKey, key: paint ? baseKey + ':' + paint : baseKey,
      label: paint ? item[1] + ' (' + locker.PAINTS[paint] + ')' : item[1] };
  }
  const textField = (text, max) => typeof text === 'string' && !/[\x00-\x1f]/.test(text) &&
    text.trim().length <= max ? text.trim() : '';
  function resolveShopBundle(entry) {
    const label = textField(entry?.name, 48);
    if (!label || !Number.isInteger(entry.id) || entry.id < 1 || entry.id >= 8192 ||
        !Number.isInteger(entry.cost) || entry.cost < 1 || entry.cost > 10000 ||
        !Array.isArray(entry.items) || entry.items.length < 2 || entry.items.length > 8) return null;
    const items = entry.items.map(item => resolveShopOffer(item?.slot, item?.id, item?.paint));
    if (items.some(item => !item) || new Set(items.map(item => item.id * 32 + item.paint)).size !== items.length)
      return null;
    return { id: entry.id, label, description: textField(entry.description, 140), cost: entry.cost, paint: 0,
      items, contents: items.map(item => item.id + ':' + item.paint).join(',') };
  }
  function readShopTabs(data, used) {
    return (Array.isArray(data?.tabs) ? data.tabs : []).slice(0, 4).flatMap(tab => {
      const name = textField(tab?.name, 32);
      if (!name || used.has(name.toLowerCase())) return [];
      const bundle = tab.type === 'bundle';
      const unique = new Map();
      for (const entry of (Array.isArray(tab.offers) ? tab.offers : []).slice(0, 8)) {
        const offer = bundle ? resolveShopBundle(entry) : resolveShopOffer(entry?.slot, entry?.id, entry?.paint, entry?.cost);
        if (offer) unique.set(bundle ? offer.id : offer.id * 32 + offer.paint, offer);
      }
      if (!unique.size) return [];
      used.add(name.toLowerCase());
      return [{ name, bundle, offers: [...unique.values()] }];
    });
  }
  const reservedShopTabs = ['career shop', 'item shop', 'drops'];
  const defaultTabs = readShopTabs(shopDefaults, new Set(reservedShopTabs));
  function configuredShopTabs() {
    const directory = shopDirectory();
    let input = '';
    try {
      const file = directory && path.join(directory, 'career-shop.json');
      if (file && fs.statSync(file).size <= 32768) input = fs.readFileSync(file, 'utf8');
    } catch {}
    if (input === shopConfigText) return shopConfig;
    shopConfigText = input;
    try {
      const used = new Set([...reservedShopTabs, ...defaultTabs.map(tab => tab.name.toLowerCase())]);
      shopConfig = readShopTabs(JSON.parse(input), used);
    } catch { shopConfig = []; }
    return shopConfig;
  }
  function sampleShopOffers(pool, count, seed, excluded = new Set()) {
    const remaining = pool.filter(offer => !excluded.has(offer.key));
    const result = [];
    while (result.length < count && remaining.length) {
      seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
      const index = Math.floor(seed / 0x100000000 * remaining.length);
      result.push(remaining[index]);
      remaining[index] = remaining.at(-1);
      remaining.pop();
    }
    return result;
  }
  function eligibleShopItems() {
    if (shopPool) return shopPool;
    const lists = locker.items();
    shopPool = [...new Map(Object.keys(shopPrices).filter(slot => slot !== 'accent').flatMap(slot => {
      const list = slot === 'body' ? slot : locker.SLOT_BY_KEY[slot]?.list;
      return (lists[list] || []).flatMap(([id]) => [0, ...(shopPaints.get(id) || [])]
        .map(paint => resolveShopOffer(slot, id, paint, shopPrices[slot] + (paint ? 200 : 0))).filter(Boolean));
    }).map(offer => [offer.key, offer])).values()];
    const directory = shopDirectory();
    if (directory) try {
      fs.mkdirSync(directory, { recursive: true });
      const rows = shopPool.map(({ slot, id, paint, cost, label }) => ({ slot, id, paint, cost, label }));
      fs.writeFileSync(path.join(directory, 'career-shop-catalog.json'), JSON.stringify(rows, null, 2) + '\n');
    } catch {}
    return shopPool;
  }
  const nonnegative = value => Number.isSafeInteger(value) && value >= 0 ? value : 0;
  function ownsShopItem(inventory, item) {
    const identity = item.id + (item.paint ? ':' + item.paint : '');
    return !!(inventory.owned[item.key] || inventory.owned['loot:' + identity] ||
      (item.slot === 'finish' && inventory.owned['accent:' + identity]) ||
      (item.slot === 'accent' && inventory.owned['finish:' + identity]));
  }
  function purchaseReceipt(inventory, product, label, paint = 0) {
    const receipts = inventory.purchaseReceipts ||= [];
    inventory.lastPurchaseReceipt = nonnegative(inventory.lastPurchaseReceipt) + 1;
    const receipt = { number: inventory.lastPurchaseReceipt, product, label, ...(paint ? { paint } : {}) };
    receipts.push(receipt);
    return receipt;
  }
  function debit(state, funds, cost, note) {
    if (funds.personal) {
      (state.wallet ||= {}).balance = funds.balance - cost;
      return;
    }
    funds.club.budget -= cost;
    if (!Array.isArray(state.ledger)) state.ledger = [];
    state.ledger.push({ date: state.currentDate, kind:'cosmetic', amount: -cost, note });
    if (state.ledger.length > 600) state.ledger.splice(0, state.ledger.length - 600);
  }
  function shopSnapshot(state, inventory) {
    const funds = process.env.RLC_SESSION_TEST === '1' ? fundsOf(state) : null;
    if (!funds) return null;
    const pool = eligibleShopItems();
    const day = Math.floor(Date.now() / (shopDay * 1000));
    const period = Math.floor(day / 2);
    const rotation = sampleShopOffers(pool, 2, (period ^ 0x5bad690d) >>> 0);
    const painted = sampleShopOffers(pool.filter(offer => offer.paint), 1, (day ^ 0x832f7ed4) >>> 0,
      new Set(rotation.map(offer => offer.key)));
    const daily = [...painted, ...sampleShopOffers(pool, 6 - painted.length, (day ^ 0xb21ad496) >>> 0,
      new Set([...rotation, ...painted].map(offer => offer.key)))];
    const stock = new Map((inventory.testContainers || []).map(container => [container.id, container]));
    const drops = dropShop.flatMap(({ id, cost }) => {
      const entry = stock.get(id);
      if (!hasContainerHash(entry) || !inventory.containerLootAvailable?.includes(id)) return [];
      return [{ id, label: entry.label, paint: 0, cost, container: true, stock: nonnegative(entry.quantity) }];
    });
    const sections = [{ name: 'Item Shop', offers: [
      ...rotation.map(offer => ({ ...offer, featured: true, expires: (period * 2 + 2) * shopDay })),
      ...daily.map(offer => ({ ...offer, expires: (day + 1) * shopDay })),
    ] }, ...defaultTabs, ...configuredShopTabs(), ...(drops.length ? [{ name: 'Drops', offers: drops }] : [])];
    const offers = sections.flatMap((section, tab) => section.offers.map(offer => ({
      ...offer, tab, code: section.bundle ? 33554432 + tab * 8192 + offer.id : tab * 2097152 + offer.id * 32 + offer.paint,
      owned: !offer.container && (offer.items || [offer]).every(item => ownsShopItem(inventory, item))
    })));
    return {
      revision: nonnegative(inventory.shopRevision),
      credits: nonnegative(inventory.shopCredits),
      budget: Math.floor(funds.balance),
      personal: funds.personal,
      pack: creditPack,
      offers, tabs: sections.map(section => section.name), bundleTabs: sections.map(section => !!section.bundle), day,
    };
  }
  const isColor = value => typeof value === 'string' && /^#[0-9a-f]{6}$/i.test(value);
  const originalNote = engine.setDayNote;
  let body = 0;
  function receiptSlot(inventory, receipt) {
    if (!Number.isSafeInteger(receipt?.product) || receipt.product < 1) return null;
    return locker.SLOTS.find(slot => {
      if (!Object.hasOwn(prices, slot.key)) return false;
      const owned = inventory.owned[slot.key + ':' + receipt.product + (receipt.paint ? ':' + receipt.paint : '')];
      if (owned !== true && !(Number.isSafeInteger(owned) && owned > 0)) return false;
      const item = locker.itemIn(slot.list, receipt.product);
      return item && (slot.key !== 'decal' || !item[2] || Number(item[2]) === body);
    }) || null;
  }
  engine.setDayNote = function inventoryNote(state, day, text) {
    if (day !== 'rlc-inventory/v1') return originalNote.apply(this, arguments);
    if (typeof text !== 'string' || text.length > 500) return fail('Invalid request.', 'Action non valide.');
    let action;
    try { action = JSON.parse(text); } catch { return fail('Invalid request.', 'Action non valide.'); }
    if (!action || typeof action !== 'object' || !engine.playerById(state, state.userPlayerId)) {
      return fail('No career player.', 'Aucun joueur de carrière.');
    }
    if (action.type === 'thumbnails') {
      if (typeof loadThumbnails === 'function' && Array.isArray(action.ids)) {
        const ids = [...new Set(action.ids.slice(0, 12))].filter(id =>
          Number.isSafeInteger(id) && id > 0 &&
          (locker.itemIn('body', id) || locker.SLOTS.some(slot => locker.itemIn(slot.list, id))));
        void loadThumbnails(ids);
      }
      return { ok: false, inventoryThumbnailsRequested: true };
    }
    if (action.type === 'catalogue') {
      const slots = locker.items?.();
      return { ok: false, inventoryCatalogue: slots && { slots, order: locker.SLOTS, paints: locker.PAINTS } };
    }
    if (action.type !== 'open' && state.pendingMatch != null) {
      return fail('Finish the current match first.', 'Termine le match en cours.');
    }
    const inventory = record(state);
    clearTournamentTitles(inventory, tournamentAwards(state));
    const preset = inventory.presets[inventory.active];
    const slot = Object.hasOwn(prices, action.slot) ? locker.SLOT_BY_KEY[action.slot] : null;
    const item = slot && Number.isSafeInteger(action.id) ? locker.itemIn(slot.list, action.id) : null;
    switch (action.type) {
      case 'open': {
        const social = inventory.social ||= { requests: [], friends: [] };
        social.requests = social.requests.filter(entry => entry.id !== 'zen' || entry.status !== 'pending' || entry.revision > 0);
        const containers = readSessionContainers();
        if (containers) {
          const prior = new Map((inventory.testContainers || []).map(entry => [entry.id, entry.quantity]));
          inventory.testContainers = containers.map(entry => ({
            ...entry, quantity: Number.isSafeInteger(prior.get(entry.id)) ? Math.max(0, prior.get(entry.id)) : 1,
          }));
        } else if (Array.isArray(inventory.testContainers)) {
          inventory.testContainers = inventory.testContainers.filter(entry =>
            !excludedContainer(entry.id, entry.label));
        }
        const pools = readContainerLoot();
        if (process.env.RLC_SESSION_TEST === '1') {
          const known = new Map((inventory.testContainers || []).map(entry => [entry.id, entry]));
          for (const { id, label } of dropShop) {
            if (pools.has(id) && !known.has(id)) known.set(id, { id, label, quantity: 0 });
          }
          inventory.testContainers = [...known.values()];
        }
        inventory.containerLootAvailable = [...pools.keys()];
        inventory.containerPreview = Object.fromEntries([...pools].map(([id, pool]) =>
          [id, [...new Map([...pool.values()].map(item => [item.quality, item.product]))]
            .sort(([a], [b]) => a - b)]));
        inventory.titles = choices(state).map(({ key, id, display, french, group, color: nativeColor, glow: nativeGlow }) => {
          const styleId = typeof id === 'string' ? id.replace(/^RLCS_20\d{2}_/, 'RLCS_2026_') : '';
          const [color, glow] = titleCatalog.styles[id] || titleCatalog.styles[styleId] || [];
          const nativeId = typeof id === 'string' && !String(key).startsWith('rlc:worlds:') ? id : '';
          return { key, display, french, group, color: nativeColor || color, glow: nativeGlow || glow, nativeId };
        });
        inventory.body = body;
        inventory.prices = { ...prices, 'boost:32': price('boost', 32) };
        break;
      }
      case 'accept-friend':
      case 'decline-friend': {
        const social = inventory.social;
        const request = social?.requests?.find(entry => entry.id === action.id && entry.status === 'pending');
        if (!request) return fail('This request is no longer pending.', 'Cette demande n’est plus en attente.');
        request.status = action.type === 'accept-friend' ? 'accepted' : 'declined';
        request.resolved = state.currentDate || null;
        if (request.status === 'accepted' && !social.friends.some(friend => friend.id === request.id))
          social.friends.push({ id: request.id, name: request.name, since: request.resolved });
        break;
      }
      case 'resend-zen-request': {
        const social = inventory.social ||= { requests: [], friends: [] };
        const previous = social.requests.find(entry => entry.id === 'zen');
        social.requests = social.requests.filter(entry => entry.id !== 'zen');
        social.friends = social.friends.filter(entry => entry.id !== 'zen');
        social.requests.push({ id: 'zen', name: 'Zen', status: 'pending', date: state.currentDate || null,
          revision: nonnegative(previous?.revision) + 1 });
        break;
      }
      case 'open-container':
      case 'open-container-native': {
        if (process.env.RLC_SESSION_TEST !== '1' || !Number.isSafeInteger(action.id)) {
          return fail('This container is unavailable.', 'Cette caisse est indisponible.');
        }
        const container = inventory.testContainers?.find(entry => entry.id === action.id);
        if (!container || container.quantity < 1 || excludedContainer(container.id, container.label)) {
          return fail('This container has already been opened.', 'Cette caisse a déjà été ouverte.');
        }
        const pool = readContainerLoot().get(container.id);
        const drawn = pool?.size ? drawContainerReward(pool) : null;
        if (!drawn) return fail('The item list for this crate is unavailable.', 'La liste des objets de cette caisse est indisponible.');
        const paints = Math.random() < 0.25 ? crateRewardPaints(drawn.product) : [];
        const paint = paints.length ? paints[Math.floor(Math.random() * paints.length)] : 0;
        const reward = paint ? { ...drawn, key: drawn.key + ':' + paint,
          label: drawn.label + ' (' + locker.PAINTS[paint] + ')', paint } : drawn;
        const owned = inventory.owned[reward.key];
        const copies = Number.isSafeInteger(owned) && owned > 0 ? owned : owned === true ? 1 : 0;
        container.quantity -= 1;
        inventory.owned[reward.key] = copies === 0 ? true : copies + 1;
        if (paint || !Object.hasOwn(prices, reward.key.split(':')[0])) {
          const extras = inventory.extraLoot ||= {};
          extras[reward.key] = reward.label;
        }
        inventory.lastContainerOpening = { id: container.id, container: container.label, ...reward };
        const receipt = purchaseReceipt(inventory, reward.product, reward.label, paint);
        if (action.type === 'open-container-native') {
          receipt.container = container.id;
        }
        break;
      }
      case 'session-case': {
        if (process.env.RLC_SESSION_TEST !== '1' || inventory.sessionCaseReward) {
          return fail('No test case available.', 'Aucune caisse de test disponible.');
        }
        const candidates = ['boost', 'wheels', 'trail'].flatMap(kind =>
          (locker.items?.()[locker.SLOT_BY_KEY[kind]?.list] || []).filter(row => Array.isArray(row) &&
            Number.isSafeInteger(row[0]) && row[0] > 0 && !inventory.owned[kind + ':' + row[0]]).map(row =>
            ({ key: kind + ':' + row[0], name: row[1] })));
        if (!candidates.length) return fail('No new test item.', 'Aucun nouvel objet de test.');
        const reward = candidates[Math.floor(Math.random() * candidates.length)];
        inventory.owned[reward.key] = true;
        inventory.sessionCaseReward = reward.name;
        break;
      }
      case 'buy': {
        if (!item) return fail('Item unavailable.', 'Objet indisponible.');
        const key = slot.key + ':' + item[0];
        if (inventory.owned[key]) break;
        const cost = price(slot.key, item[0]);
        const funds = fundsOf(state);
        if (!funds || funds.balance < cost) return insufficientFunds(funds);
        debit(state, funds, cost, item[1]);
        inventory.owned[key] = true;
        purchaseReceipt(inventory, item[0], item[1]);
        break;
      }
      case 'shop-credits':
      case 'shop-buy': {
        const shop = shopSnapshot(state, inventory);
        if (!shop) return fail('Career shop unavailable.', 'Boutique de carrière indisponible.');
        if (action.revision !== shop.revision) {
          return fail('The shop changed. Choose the offer again.', 'La boutique a changé. Sélectionne à nouveau l’offre.');
        }
        if (action.type === 'shop-credits') {
          const funds = fundsOf(state);
          if (!funds || funds.balance < creditPack.budgetCost) return insufficientFunds(funds);
          if (!Number.isSafeInteger(shop.credits + creditPack.amount)) {
            return fail('Credit limit reached.', 'Plafond de crédits atteint.');
          }
          debit(state, funds, creditPack.budgetCost, 'Career shop credits');
          inventory.shopCredits = shop.credits + creditPack.amount;
        } else {
          const offer = shop.offers.find(entry => entry.code === action.offer && entry.id === action.id &&
            entry.paint === action.paint && (entry.expires || 0) === action.expires && entry.cost === action.price &&
            (entry.contents || '') === (action.contents || ''));
          if (!offer || offer.owned) return fail('Offer unavailable.', 'Offre indisponible.');
          const quantity = action.quantity ?? 1;
          if (!Number.isSafeInteger(quantity) || quantity < 1 || quantity > (offer.container ? maxDropPurchaseQuantity : 1))
            return fail('Invalid purchase quantity.', 'Quantité d’achat invalide.');
          const total = offer.cost * quantity;
          if (shop.credits < total) return fail('Insufficient career credits.', 'Crédits de carrière insuffisants.');
          if (offer.container) {
            const container = inventory.testContainers?.find(entry => entry.id === offer.id);
            if (!hasContainerHash(container) || !Number.isSafeInteger(container.quantity) || container.quantity < 0 ||
                container.quantity + quantity > 9999 || !readContainerLoot().get(offer.id)?.size)
              return fail('Drop unavailable or stock limit reached.', 'Drop indisponible ou limite de stock atteinte.');
            inventory.shopCredits = shop.credits - total;
            container.quantity += quantity;
            const batch = quantity > 1 ? nonnegative(inventory.lastPurchaseReceipt) + 1 : 0;
            for (let index = 0; index < quantity; index++) {
              const receipt = purchaseReceipt(inventory, offer.id, offer.label);
              if (batch) receipt.batch = batch;
            }
            inventory.shopRevision = shop.revision + 1;
            break;
          }
          inventory.shopCredits = shop.credits - offer.cost;
          const batch = offer.items ? nonnegative(inventory.lastPurchaseReceipt) + 1 : 0;
          for (const item of offer.items || [offer]) {
            if (ownsShopItem(inventory, item)) continue;
            inventory.owned[item.key] = true;
            if (item.slot === 'body' || item.paint) (inventory.extraLoot ||= {})[item.key] = item.label;
            const receipt = purchaseReceipt(inventory, item.id, item.label, item.paint);
            if (batch) receipt.batch = batch;
          }
        }
        inventory.shopRevision = shop.revision + 1;
        break;
      }
      case 'equip-receipt': {
        if (process.env.RLC_SESSION_TEST === '1' && process.env.APPDATA) {
          const directory = path.join(process.env.APPDATA, 'bakkesmod', 'bakkesmod', 'data', 'rlcareermode');
          body = locker.bodyOf(Number.parseInt(read(path.join(directory, 'my_body.txt')), 10));
        }
        const receipts = inventory.purchaseReceipts || [];
        const index = receipts.findIndex(receipt => receipt.number === action.number);
        const receipt = receipts[index];
        const destination = receiptSlot(inventory, receipt);
        if (!destination) return fail('This reward cannot be equipped on the career preset.',
          'Ce gain ne peut pas être équipé sur le preset de carrière.');
        preset.items[destination.key] = { id: receipt.product, paint: receipt.paint || 0 };
        receipts.splice(index, 1);
        break;
      }
      case 'ack-purchase': {
        if (!Number.isSafeInteger(action.number)) return fail('Invalid purchase receipt.', 'Reçu invalide.');
        const receipts = inventory.purchaseReceipts || [];
        const index = receipts.findIndex(receipt => receipt.number === action.number);
        if (index >= 0) receipts.splice(index, 1);
        break;
      }
      case 'ack-purchase-batch': {
        if (!Number.isSafeInteger(action.batch) || action.batch < 1 ||
            !Number.isSafeInteger(action.number) || action.number < action.batch ||
            action.number - action.batch >= maxDropPurchaseQuantity ||
            typeof action.all !== 'boolean') return fail('Invalid purchase receipt.', 'Reçu invalide.');
        inventory.purchaseReceipts = (inventory.purchaseReceipts || []).filter(receipt =>
          receipt.batch !== action.batch || (!action.all && receipt.number > action.number));
        break;
      }
      case 'equip': {
        const paint = action.paint ?? 0;
        if (!item || !Number.isInteger(paint) || paint < 0 || (paint && (!slot.paint || !locker.PAINTS[paint])) ||
            !inventory.owned[slot.key + ':' + item[0] + (paint ? ':' + paint : '')])
          return fail('Item not owned.', 'Objet non possédé.');
        if (paint || action.paint === 0 || preset.items[slot.key]?.id !== item[0])
          preset.items[slot.key] = { id: item[0], paint };
        break;
      }
      case 'favorite': {
        const paint = action.paint || 0;
        const key = item && slot.key + ':' + item[0] + (paint ? ':' + paint : '');
        if (!item || !Number.isInteger(paint) || paint < 0 || !inventory.owned[key] || typeof action.enabled !== 'boolean') {
          return fail('Item not owned.', 'Objet non possédé.');
        }
        const favorites = inventory.favorites ||= {};
        if (action.enabled) favorites[key] = true;
        else delete favorites[key];
        break;
      }
      case 'paint': {
        const equipped = slot && preset.items[slot.key];
        if (!slot?.paint || !equipped || equipped.id !== action.id ||
            !Number.isInteger(action.paint) || action.paint < 0 || action.paint >= locker.PAINTS.length) {
          return fail('This paint cannot be applied.', 'Cette peinture ne peut pas être appliquée.');
        }
        equipped.paint = action.paint;
        break;
      }
      case 'clear':
        if (!slot) return fail('Unknown slot.', 'Emplacement inconnu.');
        delete preset.items[slot.key];
        break;
      case 'preset':
        if (!Number.isInteger(action.index) || !inventory.presets[action.index]) return fail('Unknown preset.', 'Preset inconnu.');
        inventory.active = action.index;
        break;
      case 'rename':
        if (typeof action.name !== 'string' || !action.name.trim()) return fail('Enter a preset name.', 'Saisis un nom.');
        preset.name = action.name.trim().slice(0, 32);
        break;
      case 'colors':
        if (!['blue', 'orange'].includes(action.side) || !isColor(action.primary) || !isColor(action.secondary)) {
          return fail('Invalid colors.', 'Couleurs non valides.');
        }
        preset.colors[action.side] = { primary: action.primary, secondary: action.secondary };
        break;
      case 'custom-colors':
        if (typeof action.enabled !== 'boolean') return fail('Invalid setting.', 'Réglage non valide.');
        preset.customColors = action.enabled;
        break;
      case 'reset-colors':
        if (!['blue', 'orange'].includes(action.side)) return fail('Unknown team color.', 'Équipe inconnue.');
        delete preset.colors[action.side];
        break;
      case 'title':
        if (action.key !== null && !choices(state).some(title => title.key === action.key)) {
          return fail('Title not unlocked.', 'Titre non débloqué.');
        }
        preset.title = action.key;
        break;
      default: return fail('Unknown action.', 'Action inconnue.');
    }
    if (process.env.RLC_SESSION_TEST === '1' && process.env.APPDATA) {
      try {
        const previewDirectory = path.join(process.env.APPDATA, 'bakkesmod', 'bakkesmod', 'data', 'rlcareermode');
        const activePreset = inventory.presets[inventory.active];
        const lockerFile = path.join(previewDirectory, 'locker.txt');
        const code = costume(lockerFile, activePreset, false);
        inventory.trainingLook = code || '';
        fs.writeFileSync(path.join(previewDirectory, 'overhaul-garage-preview.txt'), inventory.trainingLook + '\n', 'utf8');
      } catch {
        inventory.trainingLook = '';
      }
    }
    inventory.equippableReceipts = (inventory.purchaseReceipts || [])
      .filter(receipt => receiptSlot(inventory, receipt)).map(receipt => receipt.number);
    inventory.shop = shopSnapshot(state, inventory);
    return { ok: true };
  };
  engine.setDayNote.rlcInventory = true;

  let lineup;
  let ticket;
  let prepared;
  const originalLineup = engine.sideLineup;
  engine.sideLineup = function inventoryLineup(state, fixture, ...args) {
    const ids = originalLineup.call(this, state, fixture, ...args);
    if (fixture && !fixture.played && Array.isArray(ids)) lineup = { state, fixture, playing: ids.includes(state.userPlayerId) };
    return ids;
  };

  const originalTitles = engine.matchTitleLines;
  engine.matchTitleLines = function inventoryTitleLines(state, ids, ...args) {
    const fixture = state.pendingMatch != null ? engine.fixtureById(state, state.pendingMatch) :
      lineup && lineup.state.rlcInventory === state.rlcInventory && lineup.state.userPlayerId === state.userPlayerId ? lineup.fixture : null;
    const mayPlay = lineup?.fixture === fixture ? lineup.playing : fixture && !fixture.spectating;
    clearTournamentTitles(state.rlcInventory, tournamentAwards(state));
    const preset = state.rlcInventory?.presets?.[state.rlcInventory.active];
    const playerPreset = engine.isPlayerCareer?.(state) && preset &&
      (preset.title || Object.keys(preset.items || {}).length || Object.keys(preset.colors || {}).length);
    ticket = (state.locker == null || playerPreset) && fixture && !fixture.played && !fixture.spectating && mayPlay && preset
      ? { fixture: fixture.id, preset } : null;
    prepared = null;
    const starter = ticket && [...starters, ...tournamentCatalog(state)].find(title => title.key === preset.title);
    const title = ticket && earned(state).find(title => title.key === preset.title);
    const lines = originalTitles.call(this, title ? { ...state, locker: { title: title.key } } : state, ids, ...args);
    if (title?.key.startsWith('rlc:worlds:')) {
      return [...lines.filter(line => !line.startsWith('@you\t')), '@you\t' + title.id + '\t' + title.display];
    }
    if (!starter || title) return lines;
    return [...lines.filter(line => !line.startsWith('@you\t')), '@you\t' + starter.id + '\t'];
  };

  const read = file => {
    try { return fs.readFileSync(file, 'utf8'); } catch { return ''; }
  };
  const rgb = hex => [1, 3, 5].map(start => Number.parseInt(hex.slice(start, start + 2), 16));
  function costume(file, preset, inheritItemOverride = true) {
    const directory = path.dirname(file);
    body = locker.bodyOf(Number.parseInt(read(path.join(directory, 'my_body.txt')), 10));
    const remembered = read(path.join(directory, 'locker_restore.txt')).trim();
    const config = remembered ? '' : read(path.resolve(directory, '../../cfg/config.cfg'));
    const enabled = remembered ? remembered.split('\t')[0] === '1' : /^\s*cl_itemmod_enabled\s+"1"/m.test(config);
    const code = remembered ? remembered.split('\t')[1] : config.match(/^\s*cl_itemmod_code\s+"([^"]*)"/m)?.[1];
    const base = inheritItemOverride && enabled && code ? locker.decode(code) : null;
    const selection = locker.normalize({ on: true, presets: [preset], active: 0 });
    const itemsCode = locker.codeFor(selection, base, null, body);
    const colors = Object.entries(preset.customColors === false ? {} : preset.colors || {}).filter(([side, value]) =>
      ['blue', 'orange'].includes(side) && isColor(value?.primary) && isColor(value?.secondary));
    if (!colors.length) return itemsCode;
    const decoded = itemsCode ? locker.decode(itemsCode) : base;
    const deck = Object.fromEntries(['blue', 'orange'].map(side => [
      side, { items: {}, wheelTeam: 0, ...decoded?.[side] }
    ]));
    for (const [side, value] of colors) {
      deck[side].colors = { primary: rgb(value.primary), secondary: rgb(value.secondary) };
    }
    return locker.encode(deck);
  }

  const write = fs.writeFileSync;
  fs.writeFileSync = function inventoryWrite(file, contents, ...args) {
    if (ticket && typeof file === 'string' && typeof contents === 'string' &&
        /[\\/]data[\\/]rlcareermode[\\/]locker\.txt$/i.test(file)) {
      const current = ticket;
      ticket = null;
      try {
        const code = costume(file, current.preset);
        if (code || Object.keys(current.preset.items || {}).length) {
          const result = write.call(this, file, code + '\n', ...args);
          prepared = { ...current, file };
          return result;
        }
      } catch { /* Leave the Hub's native appearance in place. */ }
    }
    return write.call(this, file, contents, ...args);
  };

  const send = rcon.send;
  rcon.rlcPrepareLocker = async function prepareLocker(options) {
    if (!prepared) return false;
    const code = costume(prepared.file, prepared.preset);
    if (!code) return false;
    write.call(fs, prepared.file, code + '\n', 'utf8');
    return await rcon.send(['rcon_refresh_allowed', 'rlcareer_locker'], options) !== false;
  };
  rcon.send = function inventoryRcon(commands, ...args) {
    const arm = prepared && Array.isArray(commands) && commands.indexOf('rlcareer_arm ' + prepared.fixture);
    if (Number.isInteger(arm) && arm >= 0) {
      try {
        const code = costume(prepared.file, prepared.preset);
        write.call(fs, prepared.file, code + '\n', 'utf8');
        if (code && !commands.includes('rlcareer_locker')) {
          commands = [...commands.slice(0, arm), 'rlcareer_locker', ...commands.slice(arm)];
        }
      } catch { /* Match launch remains available with the native appearance. */ }
    }
    return send.call(this, commands, ...args);
  };
  return 'installed';
}

module.exports = { installInventoryEngine };
