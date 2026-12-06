'use strict';
const assert = require('node:assert/strict');
const path = require('node:path');
const vm = require('node:vm');
const { installInventoryEngine } = require('./src/inventory.cjs');
const { installInventoryUi } = require('./src/inventory-ui.cjs');
const { createThumbnailLoader } = require('./src/thumbnails.cjs');
const { installCameraBridge } = require('./src/camera-bridge.cjs');
const { createLiquipediaCameraLookup } = require('./src/liquipedia-cameras.cjs');
const cameraProfiles = require('./src/camera-profiles.json');
const fsNative = require('node:fs');
const os = require('node:os');
const titleCatalog = require('./src/title-catalog.json');

const samples = {
  boost: [[32, '(Alpha Reward) Gold Rush'], [10, 'Standard'], [2712, 'Geo Soul'], [62, 'Sparkles']],
  decal: [[4382, 'Ombre', 4284], [4870, 'Almagest']],
  goal: [[2044, 'Dueling Dragons']],
  wheels: [[1580, 'Zomba'], [1950, 'Yuzo']],
  body: [[23, 'Octane'], [4284, 'Fennec'], [3702, 'Tygris']]
};
const order = [{ key: 'boost', list: 'boost', index: 3, paint: true }, { key: 'decal', list: 'decal', index: 1, paint: true },
  { key: 'goal', list: 'goal', index: 15, paint: true },
  { key: 'wheels', list: 'wheels', index: 2, paint: true }];
const codec = process.argv[2] ? require(path.resolve(process.argv[2])) : {
  PAINTS: ['None', 'Crimson', 'Lime', 'Black'],
  encode: value => Buffer.from(JSON.stringify(value)).toString('base64'),
  decode: code => JSON.parse(Buffer.from(code, 'base64')),
  normalize: value => value,
  bodyOf: id => id,
  codeFor: () => ''
};
const locker = {
  SLOTS: order,
  SLOT_BY_KEY: Object.fromEntries(order.map(value => [value.key, value])),
  itemIn: (list, id) => samples[list]?.find(row => row[0] === id),
  items: () => samples,
  ...codec
};
let testAwards = [];
const titles = { choices: () => [{ key: 'earned', display: 'Champion', year: 2026 }, ...testAwards] };
const writes = new Map();
const directory = path.resolve('fixture/data/rlcareermode');
const file = path.join(directory, 'locker.txt');
let bodyId = 4284;
let tournamentDefinitions = '';
let containerDefinitions = '';
let containerLoot = '';
let containerPaints = '';
const shopDropDefinitions = [
  [5302, 'Sport Drop', 2580077090, [1, 2, 3]],
  [5301, 'Special Drop', 2862031586, [2, 3, 4]],
  [5303, 'Deluxe Drop', 984991300, [3, 4, 5]],
  [5300, 'Import Drop', 166346372, [4, 5, 6]],
  [5299, 'Exotic Drop', 1583244101, [5, 6]],
  [5298, 'Black Market Drop', 4246961955, [6]],
];
const shopDropCatalog = shopDropDefinitions.map(([id, label, hash]) => [id, label, hash].join('\t')).join('\n');
let shopConfig = '';
const fs = {
  statSync: () => ({ size: Buffer.byteLength(shopConfig) }),
  readFileSync: candidate => candidate.endsWith('my_body.txt') ? String(bodyId) :
    candidate.endsWith('overhaul-tournament-titles.tsv') ? tournamentDefinitions :
      candidate.endsWith('overhaul-case-catalog.tsv') ? containerDefinitions :
        candidate.endsWith('overhaul-case-loot.tsv') ? containerLoot :
          candidate.endsWith('overhaul-case-paints.tsv') ? containerPaints :
            candidate.endsWith('career-shop.json') ? shopConfig : '',
  writeFileSync: (candidate, value) => writes.set(candidate, value)
};
const rcon = { send: commands => commands };
const fixture = { id: 19, games: [{ measured: true }] };
const engine = {
  setDayNote: () => ({ native: true }),
  playerById: () => ({ id: 1 }),
  teamById: (state, id) => state.teams?.find(team => team.id === id),
  isPlayerCareer: state => state.playerCareer === true,
  fixtureById: () => fixture,
  sideLineup: () => [1, 2, 3],
  matchTitleLines: state => [state.locker?.title || 'native'],
  applyUserResult(_state, fixture) {
    if (fixture.played) return { alreadyPlayed: true };
    fixture.played = true;
    return { seriesOver: true, weWon: true };
  }
};
const shopDefaults = require('./src/career-shop-defaults.json');
assert.equal(installInventoryEngine(engine, locker, titles, rcon, fs, path, null, titleCatalog, shopDefaults), 'installed');
assert.equal(installInventoryEngine(engine, locker, titles, rcon, fs, path, null, titleCatalog), 'already-installed');
assert.deepEqual(engine.setDayNote({}, '2026-11-22', 'note'), { native: true });
assert.deepEqual(engine.matchTitleLines({ locker: null }, []), ['native']);

{
  const sessionMode = process.env.RLC_SESSION_TEST;
  const localAppData = process.env.LOCALAPPDATA;
  const now = Date.now;
  let time = Date.parse('2026-12-03T08:00:00Z');
  const career = { userPlayerId: 1, userTeamId: 7, teams: [{ id: 7, budget: 1200 }],
    currentDate: '2026-11-22', pendingMatch: null };
  const shop = (save, type, revision, offer) =>
    engine.setDayNote(save, 'rlc-inventory/v1', JSON.stringify({ type, revision, id: offer?.id, offer: offer?.code,
      paint: offer?.paint, price: offer?.cost, expires: offer?.expires || 0, contents: offer?.contents,
      quantity: offer?.quantity, credits: 9999 }));
  try {
    Date.now = () => time;
    process.env.LOCALAPPDATA = path.resolve('fixture');
    shopConfig = JSON.stringify({ tabs: [{ name: 'Mes favoris', offers: [
      { slot: 'wheels', id: 1580, cost: 500, paint: 1 }, { slot: 'wheels', id: 1580, cost: 500 },
      { slot: 'boost', id: 32, cost: 1 }
    ] }] });
    delete process.env.RLC_SESSION_TEST;
    assert.equal(shop(career, 'shop-credits', 0).ok, false);
    process.env.RLC_SESSION_TEST = '1';
    if (process.argv[2]) containerDefinitions = shopDropCatalog;
    assert.equal(shop(career, 'open').ok, true);
    assert.equal(career.rlcInventory.shop.credits, 0);
    const offers = career.rlcInventory.shop.offers;
    assert.deepEqual(career.rlcInventory.shop.tabs, ['Item Shop', 'Garage Picks', 'Bundles', 'Mes favoris',
      ...(process.argv[2] ? ['Drops'] : [])]);
    assert.deepEqual(career.rlcInventory.shop.bundleTabs, [false, false, true, false, ...(process.argv[2] ? [false] : [])]);
    if (process.argv[2]) assert.equal(career.rlcInventory.shop.offers.filter(offer => offer.container).length, 6);
    assert.deepEqual(career.rlcInventory.social.requests, []);
    assert.equal(offers.filter(offer => offer.tab === 0 && offer.featured).length, 2);
    assert.equal(offers.filter(offer => offer.tab === 0 && !offer.featured).length, 6);
    assert.ok(offers.some(offer => !offer.tab && offer.paint));
    assert.ok(offers.every(offer => offer.id !== 32));
    const [painted, standard] = offers.filter(offer => offer.tab === 3);
    assert.equal(shop(career, 'shop-buy', 0, painted).ok, false);
    assert.equal(shop(career, 'shop-credits', 0).ok, true);
    assert.equal(shop(career, 'shop-credits', 0).ok, false);
    assert.equal(shop(career, 'shop-credits', 1).ok, false);
    assert.equal(career.teams[0].budget, 200);
    assert.equal(career.rlcInventory.shop.credits, 1000);
    assert.equal(career.ledger.length, 1);
    const reloaded = JSON.parse(JSON.stringify(career));
    assert.equal(shop(reloaded, 'shop-buy', 1, { ...painted, cost: 1 }).ok, false);
    assert.equal(shop(reloaded, 'shop-buy', 1, painted).ok, true);
    assert.equal(shop(reloaded, 'shop-buy', 1, painted).ok, false);
    assert.equal(shop(reloaded, 'shop-buy', 2, painted).ok, false);
    assert.equal(shop(reloaded, 'shop-buy', 2, standard).ok, true);
    assert.equal(reloaded.rlcInventory.owned['wheels:1580'], true);
    assert.equal(reloaded.rlcInventory.owned['wheels:1580:1'], true);
    assert.equal(reloaded.rlcInventory.shopCredits, 0);
    assert.equal(reloaded.rlcInventory.purchaseReceipts.length, 2);
    assert.equal(reloaded.rlcInventory.purchaseReceipts[0].product, 1580);
    assert.equal(reloaded.rlcInventory.purchaseReceipts[0].paint, 1);
    assert.equal(reloaded.teams[0].budget, 200);
    reloaded.playerCareer = true;
    reloaded.wallet = { balance: 1600 };
    assert.equal(shop(reloaded, 'open').ok, true);
    assert.equal(reloaded.rlcInventory.shop.personal, true);
    assert.equal(reloaded.rlcInventory.shop.budget, 1600);
    assert.equal(shop(reloaded, 'shop-credits', 3).ok, true);
    assert.equal(shop(reloaded, 'shop-credits', 4).error, 'Insufficient personal funds.');
    assert.equal(reloaded.wallet.balance, 600);
    assert.equal(reloaded.teams[0].budget, 200);
    assert.equal(reloaded.ledger.length, 1);
    assert.equal(JSON.parse(JSON.stringify(reloaded)).rlcInventory.shopCredits, 1000);
    reloaded.playerCareer = false;
    const previousDaily = offers.find(offer => offer.tab === 0 && !offer.featured);
    const featured = offers.filter(offer => offer.featured);
    assert.equal(shop(career, 'open').ok, true);
    assert.deepEqual(career.rlcInventory.shop.offers.map(offer => offer.code), offers.map(offer => offer.code));
    time = featured[0].expires * 1000 - 86400000 * 2 + 1000;
    assert.equal(shop(career, 'open').ok, true);
    const beforeMidnight = career.rlcInventory.shop.offers;
    time += 86400000;
    assert.equal(shop(career, 'open').ok, true);
    assert.deepEqual(career.rlcInventory.shop.offers.filter(offer => offer.featured),
      beforeMidnight.filter(offer => offer.featured));
    assert.notDeepEqual(career.rlcInventory.shop.offers.filter(offer => !offer.tab && !offer.featured),
      beforeMidnight.filter(offer => !offer.tab && !offer.featured));
    time += 86400000;
    assert.equal(shop(career, 'shop-buy', 1, previousDaily).ok, false);
    assert.equal(shop(career, 'open').ok, true);
    assert.notDeepEqual(career.rlcInventory.shop.offers.filter(offer => offer.featured), featured);

    shopConfig = '';
    const starter = { userPlayerId: 1, userTeamId: 7, teams: [{ id: 7, budget: 2000 }], pendingMatch: null };
    assert.equal(shop(starter, 'open').ok, true);
    assert.deepEqual(starter.rlcInventory.shop.tabs, ['Item Shop', 'Garage Picks', 'Bundles',
      ...(process.argv[2] ? ['Drops'] : [])]);
    const bundle = starter.rlcInventory.shop.offers.find(offer => offer.label === 'Fennec Starter Kit');
    assert.deepEqual(bundle.items.map(item => item.id), [4284, 1950, 62]);
    starter.rlcInventory.owned['wheels:1950'] = true;
    assert.equal(shop(starter, 'shop-credits', 0).ok, true);
    assert.equal(shop(starter, 'shop-buy', 1, bundle).ok, false);
    assert.equal(starter.rlcInventory.owned['loot:4284'], undefined);
    assert.equal(shop(starter, 'shop-credits', 1).ok, true);
    assert.equal(shop(starter, 'shop-buy', 2, { ...bundle, contents: '62:0,32:0' }).ok, false);
    assert.equal(starter.rlcInventory.shopCredits, 2000);
    assert.equal(shop(starter, 'shop-buy', 2, bundle).ok, true);
    assert.equal(starter.rlcInventory.shopCredits, 800);
    assert.deepEqual(starter.rlcInventory.purchaseReceipts.map(receipt => receipt.product), [4284, 62]);
    const [firstReceipt, nextReceipt] = starter.rlcInventory.purchaseReceipts;
    assert.equal(firstReceipt.batch, nextReceipt.batch);
    starter.rlcInventory.purchaseReceipts.push({ number: 10, product: 32, label: 'Other purchase' });
    const acknowledge = (receipt, all, save = starter) => engine.setDayNote(save, 'rlc-inventory/v1', JSON.stringify({
      type: 'ack-purchase-batch', batch: receipt.batch, number: receipt.number, all
    }));
    assert.equal(acknowledge(firstReceipt, false).ok, true);
    assert.deepEqual(starter.rlcInventory.purchaseReceipts.map(receipt => receipt.number), [nextReceipt.number, 10]);
    assert.equal(acknowledge(nextReceipt, true).ok, true);
    assert.deepEqual(starter.rlcInventory.purchaseReceipts.map(receipt => receipt.number), [10]);
    assert.equal(starter.rlcInventory.owned['wheels:1950'], true);
    assert.equal(shop(starter, 'shop-buy', 3, bundle).ok, false);
    assert.equal(career.rlcInventory.shopCredits, 1000);
    containerDefinitions = '5301\tSpecial Drop\t2862031586\n133\tGolden Gift';
    containerLoot = '5301\t1580\t5\t2\tZomba\n5301\t2044\t3\t15\tDueling Dragons';
    const dropsCareer = { userPlayerId: 1, userTeamId: 7, teams: [{ id: 7, budget: 3000 }] };
    assert.equal(shop(dropsCareer, 'open').ok, true);
    assert.equal(dropsCareer.rlcInventory.shop.tabs.at(-1), 'Drops');
    const drop = dropsCareer.rlcInventory.shop.offers.find(offer => offer.container && offer.id === 5301);
    assert.equal(drop.id, 5301);
    assert.equal(dropsCareer.rlcInventory.shop.offers.some(offer => offer.container && offer.id === 133), false);
    assert.equal(shop(dropsCareer, 'shop-credits', 0).ok, true);
    assert.equal(shop(dropsCareer, 'shop-buy', 1, drop).ok, true);
    assert.equal(shop(dropsCareer, 'shop-buy', 2, drop).ok, true);
    assert.equal(dropsCareer.rlcInventory.shopCredits, 600);
    assert.equal(dropsCareer.rlcInventory.testContainers.find(entry => entry.id === 5301).quantity, 3);
    const reloadedDrops = JSON.parse(JSON.stringify(dropsCareer));
    assert.equal(shop(reloadedDrops, 'open').ok, true);
    assert.equal(reloadedDrops.rlcInventory.testContainers.find(entry => entry.id === 5301).quantity, 3);
    {
      const random = Math.random;
      const rolls = [0.69, process.argv[2] ? 0.18 : 0, 0.99];
      try {
        Math.random = () => rolls.shift();
        assert.equal(engine.setDayNote(reloadedDrops, 'rlc-inventory/v1',
          JSON.stringify({ type: 'open-container-native', id: 5301 })).ok, true);
      } finally { Math.random = random; }
    }
    assert.equal(reloadedDrops.rlcInventory.testContainers.find(entry => entry.id === 5301).quantity, 2);
    assert.equal(reloadedDrops.rlcInventory.lastContainerOpening.product, 1950);
    assert.equal(shop(reloadedDrops, 'shop-buy', 3, { ...drop, quantity: 3 }).ok, true);
    assert.equal(reloadedDrops.rlcInventory.testContainers.find(entry => entry.id === 5301).quantity, 5);
    assert.equal(reloadedDrops.rlcInventory.shopCredits, 0);
    assert.equal(reloadedDrops.rlcInventory.shop.offers.find(offer => offer.id === 5301).owned, false);
    assert.equal(shop(reloadedDrops, 'shop-buy', 4, { ...drop, quantity: 0 }).ok, false);
    assert.equal(shop(reloadedDrops, 'shop-buy', 4, { ...drop, quantity: 9 }).ok, false);
    assert.equal(shop(reloadedDrops, 'shop-credits', 4).ok, true);
    assert.equal(shop(reloadedDrops, 'shop-credits', 5).ok, true);
    const previousReceiptNumber = reloadedDrops.rlcInventory.lastPurchaseReceipt;
    const previousReceipts = [...reloadedDrops.rlcInventory.purchaseReceipts];
    assert.equal(shop(reloadedDrops, 'shop-buy', 6, { ...drop, quantity: 9 }).ok, true);
    assert.equal(reloadedDrops.rlcInventory.shopCredits, 200);
    assert.equal(reloadedDrops.rlcInventory.testContainers.find(entry => entry.id === 5301).quantity, 14);
    const nineReceipts = reloadedDrops.rlcInventory.purchaseReceipts.slice(previousReceipts.length);
    assert.deepEqual(nineReceipts.map(receipt => receipt.number),
      Array.from({ length: 9 }, (_, index) => previousReceiptNumber + index + 1));
    assert.ok(nineReceipts.every(receipt => receipt.product === 5301 && receipt.batch === nineReceipts[0].number));
    assert.equal(acknowledge(nineReceipts[0], false, reloadedDrops).ok, true);
    assert.deepEqual(reloadedDrops.rlcInventory.purchaseReceipts, [...previousReceipts, ...nineReceipts.slice(1)]);
    assert.equal(acknowledge(nineReceipts[8], true, reloadedDrops).ok, true);
    assert.deepEqual(reloadedDrops.rlcInventory.purchaseReceipts, previousReceipts);
    shopConfig = JSON.stringify({ tabs: [{ name: 'Stock check', offers: [{ slot: 'wheels', id: 1950, paint: 0 },
      { slot: 'wheels', id: 1950, paint: 1 }] }] });
    assert.equal(shop(reloadedDrops, 'open').ok, true);
    assert.equal(reloadedDrops.rlcInventory.shop.offers.find(offer => offer.id === 1950 && !offer.paint).owned, true);
    assert.equal(reloadedDrops.rlcInventory.shop.offers.find(offer => offer.id === 1950 && offer.paint === 1).owned, false);
    const friendAction = (save, type) => engine.setDayNote(save, 'rlc-inventory/v1', JSON.stringify({ type, id: 'zen' }));
    reloadedDrops.rlcInventory.social.requests.push({ id: 'zen', name: 'Zen', status: 'pending' });
    assert.equal(shop(reloadedDrops, 'open').ok, true);
    assert.deepEqual(reloadedDrops.rlcInventory.social.requests, []);
    assert.equal(friendAction(reloadedDrops, 'resend-zen-request').ok, true);
    assert.equal(friendAction(reloadedDrops, 'accept-friend').ok, true);
    assert.equal(friendAction(reloadedDrops, 'accept-friend').ok, false);
    assert.deepEqual(reloadedDrops.rlcInventory.social.friends.map(friend => friend.name), ['Zen']);
    const decline = JSON.parse(JSON.stringify(dropsCareer));
    assert.equal(friendAction(decline, 'resend-zen-request').ok, true);
    assert.equal(friendAction(decline, 'decline-friend').ok, true);
    assert.equal(shop(decline, 'open').ok, true);
    assert.deepEqual(decline.rlcInventory.social.friends, []);
    assert.equal(decline.rlcInventory.social.requests[0].status, 'declined');
    reloadedDrops.rlcInventory.social.friends.push({ id: 'other', name: 'Other' });
    assert.equal(friendAction(reloadedDrops, 'resend-zen-request').ok, true);
    assert.deepEqual(reloadedDrops.rlcInventory.social.friends.map(friend => friend.id), ['other']);
    assert.equal(reloadedDrops.rlcInventory.social.requests[0].status, 'pending');
    assert.equal(reloadedDrops.rlcInventory.social.requests[0].revision, 2);
    assert.equal(friendAction(reloadedDrops, 'decline-friend').ok, true);
    assert.equal(friendAction(reloadedDrops, 'resend-zen-request').ok, true);
    assert.equal(reloadedDrops.rlcInventory.social.requests[0].revision, 3);
    assert.equal(friendAction(reloadedDrops, 'accept-friend').ok, true);
    assert.deepEqual(reloadedDrops.rlcInventory.social.friends.map(friend => friend.id), ['other', 'zen']);
    if (process.argv[2]) {
      containerLoot = '';
      const allDrops = { userPlayerId: 1, userTeamId: 7, teams: [{ id: 7, budget: 0 }] };
      containerDefinitions = shopDropCatalog.replace('\t2580077090', '');
      assert.equal(shop(allDrops, 'open').ok, true);
      assert.ok(!allDrops.rlcInventory.shop.offers.some(offer => offer.id === 5302 && offer.container));
      containerDefinitions = shopDropCatalog;
      assert.equal(shop(allDrops, 'open').ok, true);
      allDrops.rlcInventory.shopCredits = 10000;
      assert.equal(shop(allDrops, 'open').ok, true);
      for (const [id, , hash, qualities] of shopDropDefinitions) {
        const inventory = allDrops.rlcInventory;
        const offer = inventory.shop.offers.find(entry => entry.container && entry.id === id);
        const stock = inventory.testContainers.find(entry => entry.id === id);
        assert.equal(stock.hash, hash);
        assert.deepEqual(inventory.containerPreview[id].map(([quality]) => quality), qualities);
        const balance = inventory.shopCredits;
        const initialStock = stock.quantity;
        assert.equal(shop(allDrops, 'shop-buy', inventory.shop.revision, { ...offer, quantity: 2 }).ok, true);
        assert.equal(inventory.shopCredits, balance - 2 * offer.cost);
        assert.equal(stock.quantity, initialStock + 2);
        const random = Math.random;
        try {
          Math.random = () => 0.27;
          const openDrop = () => engine.setDayNote(allDrops, 'rlc-inventory/v1', JSON.stringify({ type: 'open-container-native', id }));
          assert.equal(openDrop().ok, true);
          const reward = inventory.lastContainerOpening;
          const copies = Number(inventory.owned[reward.key]);
          assert.ok(qualities.includes(reward.quality));
          assert.equal(inventory.purchaseReceipts.at(-1).container, id);
          assert.equal(openDrop().ok, true);
          assert.equal(stock.quantity, initialStock);
          assert.equal(inventory.owned[reward.key], copies + 1);
        } finally { Math.random = random; }
      }
      containerDefinitions = "3049\tGolden Egg '18\t2172481421";
      containerLoot = '3049\t1580\t5\t2\tZomba';
      containerPaints = '# Career crate paint catalogue\n1580\t12,4,0,14';
      assert.equal(shop(allDrops, 'open').ok, true);
      const egg = allDrops.rlcInventory.testContainers.find(entry => entry.id === 3049);
      egg.quantity = 3;
      const openEgg = (paintRoll, variantRoll) => {
        const random = Math.random;
        const rolls = [0.5, 0.5, paintRoll, variantRoll];
        try {
          Math.random = () => rolls.shift();
          return engine.setDayNote(allDrops, 'rlc-inventory/v1', JSON.stringify({ type: 'open-container-native', id: 3049 }));
        } finally { Math.random = random; }
      };
      assert.equal(openEgg(0.249999, 0).ok, true);
      assert.equal(allDrops.rlcInventory.lastContainerOpening.key, 'wheels:1580:12');
      assert.equal(allDrops.rlcInventory.purchaseReceipts.at(-1).paint, 12);
      assert.equal(allDrops.rlcInventory.purchaseReceipts.at(-1).container, 3049);
      const paintedCopies = Number(allDrops.rlcInventory.owned['wheels:1580:12']);
      assert.equal(openEgg(0.25, 0.99).ok, true);
      assert.equal(allDrops.rlcInventory.lastContainerOpening.key, 'wheels:1580');
      assert.equal(allDrops.rlcInventory.purchaseReceipts.at(-1).paint, undefined);
      assert.equal(openEgg(0, 0).ok, true);
      assert.equal(allDrops.rlcInventory.owned['wheels:1580:12'], paintedCopies + 1);
      assert.equal(egg.quantity, 0);
      const receipt = allDrops.rlcInventory.purchaseReceipts.at(-1);
      assert.equal(engine.setDayNote(allDrops, 'rlc-inventory/v1',
        JSON.stringify({ type: 'equip-receipt', number: receipt.number })).ok, true);
      assert.deepEqual(allDrops.rlcInventory.presets[0].items.wheels, { id: 1580, paint: 12 });
    }
  } finally {
    Date.now = now;
    shopConfig = '';
    containerDefinitions = '';
    containerLoot = '';
    containerPaints = '';
    if (localAppData === undefined) delete process.env.LOCALAPPDATA;
    else process.env.LOCALAPPDATA = localAppData;
    if (sessionMode === undefined) delete process.env.RLC_SESSION_TEST;
    else process.env.RLC_SESSION_TEST = sessionMode;
  }
}

const state = { userPlayerId: 1, userTeamId: 7, teams: [{ id: 7, budget: 2500 }],
  currentDate: '2026-11-22', pendingMatch: null, locker: null };
const act = (type, args) => engine.setDayNote(state, 'rlc-inventory/v1', JSON.stringify({ type, ...args }));
assert.equal(act('open').ok, true);
assert.equal(state.rlcInventory.titles.length, 22);

assert.equal(act('equip', { slot: 'boost', id: 32 }).ok, false);
assert.equal(act('buy', { slot: 'boost', id: 32 }).ok, true);
assert.equal(act('buy', { slot: 'boost', id: 32 }).ok, true);
assert.equal(act('favorite', { slot: 'boost', id: 32, enabled: true }).ok, true);
assert.equal(act('favorite', { slot: 'boost', id: 10, enabled: true }).ok, false);
assert.equal(JSON.parse(JSON.stringify(state)).rlcInventory.favorites['boost:32'], true);
assert.deepEqual(state.rlcInventory.purchaseReceipts.map(receipt => receipt.product), [32]);
assert.equal(act('buy', { slot: 'decal', id: 4382 }).ok, false);
assert.equal(state.teams[0].budget, 100);
assert.equal(state.ledger.length, 1);
assert.equal(state.ledger[0].amount, -2400);
state.playerCareer = true;
assert.equal(act('buy', { slot: 'boost', id: 10 }).ok, false);
state.playerCareer = false;
assert.equal(act('equip', { slot: 'boost', id: 32 }).ok, true);
state.teams[0].budget += 1100;
assert.equal(act('buy', { slot: 'decal', id: 4382 }).ok, true);
assert.equal(act('buy', { slot: 'goal', id: 2044 }).ok, true);
assert.equal(act('equip', { slot: 'decal', id: 4382 }).ok, true);
assert.equal(act('equip', { slot: 'goal', id: 2044 }).ok, true);
assert.equal(act('paint', { slot: 'decal', id: 4382, paint: 1 }).ok, true);
assert.equal(act('paint', { slot: 'goal', id: 2044, paint: 3 }).ok, true);
assert.equal(act('paint', { slot: 'goal', id: 4382, paint: 1 }).ok, false);
assert.equal(act('paint', { slot: 'goal', id: 2044, paint: 99 }).ok, false);
assert.equal(act('equip', { slot: 'decal', id: 4382 }).ok, true);
assert.equal(state.rlcInventory.presets[0].items.decal.paint, 1);
assert.equal(act('title', { key: 'unearned' }).ok, false);
assert.equal(act('title', { key: 'earned' }).ok, true);
assert.equal(act('title', { key: 'id:S35_SuperSonic_Legend' }).ok, true);
assert.equal(act('colors', { side: 'blue', primary: '#123456', secondary: '#fedcba' }).ok, true);
assert.equal(act('colors', { side: 'blue', primary: 'bad', secondary: '#000000' }).ok, false);
assert.equal(act('preset', { index: 1 }).ok, true);
assert.deepEqual(state.rlcInventory.presets[1].items, {});
assert.equal(act('preset', { index: 0 }).ok, true);
const originalTrainingSession = process.env.RLC_SESSION_TEST;
const originalTrainingAppData = process.env.APPDATA;
process.env.RLC_SESSION_TEST = '1';
process.env.APPDATA ||= directory;
assert.equal(act('open').ok, true);
const trainingLook = locker.decode(state.rlcInventory.trainingLook);
assert.deepEqual(trainingLook.blue.colors, { primary: [18, 52, 86], secondary: [254, 220, 186] });
if (process.argv[2]) assert.equal(trainingLook.blue.items[3].id, 32);
assert.equal(act('preset', { index: 1 }).ok, true);
assert.equal(state.rlcInventory.trainingLook, '');
assert.equal(act('preset', { index: 0 }).ok, true);
if (originalTrainingSession === undefined) delete process.env.RLC_SESSION_TEST;
else process.env.RLC_SESSION_TEST = originalTrainingSession;
if (originalTrainingAppData === undefined) delete process.env.APPDATA;
else process.env.APPDATA = originalTrainingAppData;


// Earlier saves omit the native Hub locker property until it is configured.
delete state.locker;
engine.sideLineup(state, fixture);
assert.deepEqual(engine.matchTitleLines(state, []), ['native', '@you\tS35_SuperSonic_Legend\t']);
assert.equal(act('title', { key: 'id:AutoTour_23_SuperSonicLegend_1' }).ok, false);
state.rlcInventory.presets[1].title = 'id:AutoTour_23_SuperSonicLegend_2';
act('open');
assert.equal(state.rlcInventory.presets[1].title, null);
assert.equal(state.rlcInventory.titles.some(title => title.key.includes('AutoTour_')), false);
testAwards = [
  { key: 'id:AutoTour_23_SuperSonicLegend_1', id: 'AutoTour_23_SuperSonicLegend_1',
    display: 'Season 23 Tournament Winner', kind: 'tournament_champion' },
  { key: 'worlds-2026', id: 'RLCS_2026_World_Champion', display: '2026 World Champion',
    kind: 'worlds_champion', year: 2026 },
  { key: 'worlds-2028', id: 'RLCS_2028_World_Champion', display: '2028 World Champion',
    kind: 'worlds_champion', year: 2028 },
];
assert.equal(act('open').ok, true);
assert.equal(act('title', { key: testAwards[0].key }).ok, true);
assert.equal(state.rlcInventory.titles.find(title => title.key === 'worlds-2026').nativeId, 'RLCS_2026_World_Champion');
const doubleChampion = state.rlcInventory.titles.find(title => title.key === 'rlc:worlds:2');
assert.equal(doubleChampion.nativeId, '');
assert.deepEqual([doubleChampion.color, doubleChampion.glow], titleCatalog.styles.RLCS_2026_World_Champion);
assert.equal(state.rlcInventory.titles.find(title => title.key === 'worlds-2028').glow, doubleChampion.glow);
const originalSessionFlag = process.env.RLC_SESSION_TEST;
const originalContainerAppData = process.env.APPDATA;
process.env.RLC_SESSION_TEST = '1';
process.env.APPDATA ||= directory;
containerDefinitions = '104\tRare Drop\n104\tRare Drop\n133\tGolden Gift\n2487\tAccelerator\n2731\tCrate - Spring Fever (Unlocked)\n60001\tAccolade XXV\ninvalid\tIgnore\n0\tIgnore';
assert.equal(act('open').ok, true);
assert.deepEqual(state.rlcInventory.testContainers.filter(entry => entry.quantity > 0), [
  { id: 133, label: 'Golden Gift', quantity: 1 }, { id: 104, label: 'Rare Drop', quantity: 1 },
]);
containerDefinitions = '';
assert.equal(act('open').ok, true);
assert.equal(state.rlcInventory.testContainers.filter(entry => entry.quantity > 0).length, 2);
const openingState = structuredClone(state);
const openingAct = (type, args) => engine.setDayNote(openingState, 'rlc-inventory/v1', JSON.stringify({ type, ...args }));
assert.equal(openingAct('open-container', { id: 104 }).ok, false);
assert.equal(openingState.rlcInventory.testContainers.find(entry => entry.id === 104).quantity, 1);
containerLoot = '104\t32\t5\t3\tGold Rush\n104\t2044\t6\t15\tDueling Dragons\n133\t32\t5\t3\tGold Rush';
const originalRandom = Math.random;
const openWithRoll = (id, roll) => {
  try {
    Math.random = () => roll;
    return openingAct('open-container', { id });
  } finally { Math.random = originalRandom; }
};
const openFirstReward = id => openWithRoll(id, 0);
assert.equal(openWithRoll(104, 0.79).ok, true);
const opened = openingState.rlcInventory.lastContainerOpening;
assert.equal(opened.id, 104);
assert.equal(opened.product, 32);
assert.equal(opened.quality, 5);
const copiesAfterOpening = Number(openingState.rlcInventory.owned[opened.key]);
assert.ok(copiesAfterOpening >= 1);
assert.equal(openingState.rlcInventory.purchaseReceipts.at(-1).product, opened.product);
assert.equal(openingAct('open-container', { id: 104 }).ok, false);
containerDefinitions = '104\tRare Drop\n133\tGolden Gift';
assert.equal(openingAct('open').ok, true);
assert.equal(openingState.rlcInventory.testContainers.find(entry => entry.id === 104).quantity, 0);
assert.equal(openingState.rlcInventory.testContainers.find(entry => entry.id === 133).quantity, 1);
try {
  Math.random = () => 0;
  assert.equal(openingAct('open-container-native', { id: 133 }).ok, true);
} finally { Math.random = originalRandom; }
assert.equal(openingState.rlcInventory.purchaseReceipts.at(-1).container, 133);
assert.equal(openingState.rlcInventory.owned[opened.key], copiesAfterOpening + 1);
assert.equal(JSON.parse(JSON.stringify(openingState)).rlcInventory.owned[opened.key], copiesAfterOpening + 1);
const received = openingState.rlcInventory.purchaseReceipts.at(-1);
assert.ok(openingState.rlcInventory.equippableReceipts.includes(received.number));
const activePreset = openingState.rlcInventory.presets[openingState.rlcInventory.active];
activePreset.items.boost = { id: 10, paint: 0 };
const decalBefore = structuredClone(activePreset.items.decal);
assert.equal(openingAct('equip-receipt', { number: received.number }).ok, true);
assert.deepEqual(activePreset.items.boost, { id: 32, paint: 0 });
assert.deepEqual(activePreset.items.decal, decalBefore);
assert.equal(openingAct('equip-receipt', { number: received.number }).ok, false);
assert.equal(openingState.rlcInventory.owned[opened.key], copiesAfterOpening + 1);
const wrongBody = { number: 90000, product: 4382, label: 'Ombre' };
openingState.rlcInventory.owned['decal:4382'] = true;
openingState.rlcInventory.purchaseReceipts.push(wrongBody);
const originalBody = bodyId;
bodyId = 23;
assert.equal(openingAct('equip-receipt', { number: wrongBody.number }).ok, false);
assert.ok(openingState.rlcInventory.purchaseReceipts.some(receipt => receipt.number === wrongBody.number));
bodyId = originalBody;

openingState.rlcInventory.testContainers.push({ id: 2487, label: 'Accelerator', quantity: 1 });
assert.equal(openFirstReward(2487).ok, false);
containerDefinitions = '';
assert.equal(openingAct('open').ok, true);
assert.ok(openingState.rlcInventory.testContainers.every(entry => entry.id !== 2487));
const alternate = structuredClone(state);
const alternateRoll = [0.81, 0];
try {
  Math.random = () => alternateRoll.shift();
  assert.equal(engine.setDayNote(alternate, 'rlc-inventory/v1', JSON.stringify({ type: 'open-container', id: 104 })).ok, true);
} finally { Math.random = originalRandom; }
assert.equal(alternate.rlcInventory.lastContainerOpening.product, 2044);
assert.equal(alternate.rlcInventory.lastContainerOpening.quality, 6);
if (process.argv[2]) {
  const openingWithoutNativeTable = structuredClone(state);
  containerDefinitions = "3049\tGolden Egg '18";
  containerLoot = '';
  const openEgg = type => engine.setDayNote(openingWithoutNativeTable, 'rlc-inventory/v1',
    JSON.stringify({ type, id: 3049 }));
  assert.equal(openEgg('open').ok, true);
  assert.deepEqual(openingWithoutNativeTable.rlcInventory.containerPreview[3049].map(([quality]) => quality),
    [2, 3, 4, 5, 6]);
  try {
    Math.random = () => 0;
    assert.equal(openEgg('open-container-native').ok, true);
  } finally { Math.random = originalRandom; }
  assert.equal(openingWithoutNativeTable.rlcInventory.lastContainerOpening.product, 1130);
  assert.equal(openingWithoutNativeTable.rlcInventory.lastContainerOpening.quality, 2);
  assert.equal(openingWithoutNativeTable.rlcInventory.testContainers.find(entry => entry.id === 3049).quantity, 0);
  assert.equal(openEgg('open-container-native').ok, false);
  const egg = openingWithoutNativeTable.rlcInventory.testContainers.find(entry => entry.id === 3049);
  egg.quantity = 25;
  assert.equal(openEgg('open').ok, true);
  assert.equal(openingWithoutNativeTable.rlcInventory.testContainers.find(entry => entry.id === 3049).quantity, 25);
  assert.equal(openEgg('open-container-native').ok, true);
  assert.equal(openEgg('open').ok, true);
  assert.equal(openingWithoutNativeTable.rlcInventory.testContainers.find(entry => entry.id === 3049).quantity, 24);

}

if (originalSessionFlag === undefined) delete process.env.RLC_SESSION_TEST;
else process.env.RLC_SESSION_TEST = originalSessionFlag;
if (originalContainerAppData === undefined) delete process.env.APPDATA;
else process.env.APPDATA = originalContainerAppData;
testAwards = [];
act('open');
const previousAppData = process.env.APPDATA;
process.env.APPDATA ||= directory;
tournamentDefinitions = [
  'AutoTour_23_SuperSonicLegend_1\tS23 Tournament Winner\t16777215\t0',
  'AutoTour_23_GrandChampion_1\tS23 Tournament Winner\t16777215\t0',
  'NotATournament\tUnrelated title\t16777215\t0',
].join('\n');
assert.equal(act('open').ok, true);
assert.equal(state.rlcInventory.titles.filter(title => title.group === 'tournament').length, 0);
assert.equal(act('title', { key: 'id:AutoTour_23_SuperSonicLegend_1' }).ok, false);
state.rlcInventory.tournamentTitles = [{
  id: 'AutoTour_23_SuperSonicLegend_1', display: 'Offline fallback', color: '000000',
}];
assert.equal(act('open').ok, true);
assert.equal(state.rlcInventory.titles.filter(title => title.group === 'tournament').length, 1);
assert.equal(state.rlcInventory.titles.find(title => title.group === 'tournament').display, 'S23 Tournament Winner');
assert.equal(act('title', { key: 'id:AutoTour_23_SuperSonicLegend_1' }).ok, true);
assert.equal(act('title', { key: 'id:AutoTour_23_GrandChampion_1' }).ok, false);
assert.equal(act('title', { key: 'id:NotATournament' }).ok, false);
tournamentDefinitions = '';
state.rlcInventory.tournamentTitles = [{
  id: 'AutoTour_23_SuperSonicLegend_2', display: 'S23 Tournament Winner (SSL Pink)', color: 'FFD7EF', glow: 'FF69B4',
}];
assert.equal(act('open').ok, true);
assert.equal(act('title', { key: 'id:AutoTour_23_SuperSonicLegend_2' }).ok, true);
assert.ok(state.rlcInventory.titles.some(title => title.nativeId === 'AutoTour_23_SuperSonicLegend_2' &&
  title.group === 'tournament' && title.glow === 'FF69B4'));
delete state.rlcInventory.tournamentTitles;
if (previousAppData === undefined) delete process.env.APPDATA;
else process.env.APPDATA = previousAppData;
act('open');
assert.equal(act('title', { key: 'id:S35_SuperSonic_Legend' }).ok, true);
engine.matchTitleLines(state, []);
fs.writeFileSync(file, '\n');
const deck = locker.decode(writes.get(file).trim());
assert.deepEqual(deck.blue.colors, { primary: [18, 52, 86], secondary: [254, 220, 186] });
if (process.argv[2]) {
  assert.equal(deck.blue.items[3].id, 32);
  assert.deepEqual(deck.blue.items[1], { id: 4382, paint: 1 });
  assert.deepEqual(deck.orange.items[15], { id: 2044, paint: 3 });
  bodyId = 23;
  engine.matchTitleLines(state, []);
  fs.writeFileSync(file, '\n');
  assert.equal(locker.decode(writes.get(file).trim()).blue.items[1], undefined);
  bodyId = 4284;
}
assert.equal(act('custom-colors', { enabled: false }).ok, true);
engine.matchTitleLines(state, []);
fs.writeFileSync(file, '\n');
if (process.argv[2]) assert.equal(locker.decode(writes.get(file).trim()).blue.colors, null);
assert.equal(state.rlcInventory.presets[0].colors.blue.primary, '#123456');
act('custom-colors', { enabled: true });
engine.matchTitleLines(state, []);
fs.writeFileSync(file, '\n');
assert.deepEqual(rcon.send(['rcon_refresh_allowed', 'rlcareer_arm 19']),
  ['rcon_refresh_allowed', 'rlcareer_locker', 'rlcareer_arm 19']);
const withLocker = ['rcon_refresh_allowed', 'rlcareer_locker', 'rlcareer_arm 19'];
const selectedCode = writes.get(file);
writes.set(file, 'stale');
void rcon.rlcPrepareLocker({ port: 9002 }).then(sent => assert.equal(sent, true));
assert.equal(writes.get(file), selectedCode);
writes.set(file, 'stale');
assert.deepEqual(rcon.send(withLocker), withLocker);
assert.equal(writes.get(file), selectedCode);
assert.deepEqual(rcon.send(['rlcareer_arm 19 spectate']), ['rlcareer_arm 19 spectate']);
fixture.spectating = true;
assert.deepEqual(engine.matchTitleLines(state, []), ['native']);
fs.writeFileSync(file, '\n');
assert.equal(writes.get(file), '\n');
fixture.spectating = false;
engine.applyUserResult(state, fixture, {});
engine.applyUserResult(state, fixture, {});
assert.equal(state.teams[0].budget, 100);

async function testUi() {
  const listeners = new Map();
  const actions = [];
  let html = '';
  const ctx = vm.createContext({
    S: { career: state, saveId: 'save1', lang: 'en' },
    tab: 'inventory',
    topbarHtml: () => '<button class="" data-action="tab" data-tab="inbox">Office</button>',
    tabInnerHtml: () => '<div>Native</div>',
    window: { hub: {
      lockerItems: async () => ({ order, slots: {}, paints: locker.PAINTS }),
      setDayNote: async (...args) => {
        actions.push(args);
        if (JSON.parse(args[0].text).type === 'catalogue') return act('catalogue');
        return { ok: true, career: state, saveId: 'save1', lang: 'en' };
      }
    } },
    document: { addEventListener: (name, listener) => {
      const previous = listeners.get(name);
      listeners.set(name, previous ? event => { previous(event); return listener(event); } : listener);
    }, createElement: () => ({}),
      querySelectorAll: () => [], head: { appendChild() {} } },
    queueMicrotask,
    render() { html = vm.runInContext('tabInnerHtml()', ctx); },
    esc: value => String(value).replaceAll('&', '&amp;').replaceAll('<', '&lt;').replaceAll('"', '&quot;')
  });
  const hidden = vm.createContext({ ...ctx, window: { hub: ctx.window.hub }, render() {},
    document: { ...ctx.document, addEventListener(name) { assert.equal(name, 'click'); } } });
  assert.equal(vm.runInContext('(' + installInventoryUi.toString() + ')(true)', hidden), 'installed');
  const hiddenTopbar = vm.runInContext('topbarHtml()', hidden);
  assert.doesNotMatch(hiddenTopbar, /data-tab="inventory"/);
  assert.match(hiddenTopbar, /data-rlc-session="start"/);
  assert.equal(vm.runInContext('tabInnerHtml()', hidden), '<div>Native</div>');
  const hiddenGarage = hidden.window.__rlcCareerGarage;
  const hiddenRows = await hiddenGarage.snapshot();
  const presetRow = hiddenRows.findIndex(row => row[0] === 'preset');
  assert.ok(presetRow >= 0);
  assert.equal(await hiddenGarage.dispatch('preset', presetRow), '');
  assert.ok(actions.some(([request]) => request.text === JSON.stringify({ type: 'preset', index: 0 })));

  assert.equal(vm.runInContext('(' + installInventoryUi.toString() + ')(true, true)', ctx), 'installed');
  assert.match(vm.runInContext('topbarHtml()', ctx), /data-tab="inventory">Inventory.*data-tab="inbox"/);
  await new Promise(resolve => setImmediate(resolve));
  assert.match(html, /Club budget · \$100/);
  assert.match(html, /Save colors/);
  assert.match(html, /Use Inventory colors in matches/);
  assert.match(html, /data-inv-paint="4382"/);
  assert.match(html, /data-inv-paint="2044"/);
  assert.match(html, /Required body · Fennec/);
  listeners.get('click')({ target: { closest: () => ({ dataset: { inv: 'pane', key: 'shop' } }) } });
  assert.match(html, /Alpha Boost/);
  assert.match(html, /Gold Rush/);
  assert.equal((html.match(/<article class="inv-item">/g) || []).length +
    (html.match(/class="inv-item inv-placeholder"/g) || []).length, 12);
  listeners.get('click')({ target: { closest: () => ({ dataset: { inv: 'pane', key: 'owned' } }) } });
  assert.match(html, /Gold Rush/);
  assert.doesNotMatch(html, /<strong title="Standard"/);
  listeners.get('click')({ target: { closest: () => ({ dataset: { inv: 'pane', key: 'titles' } }) } });
  assert.match(html, /Champion/);
  assert.match(html, /type="radio"/);
  assert.match(html, /S21 Supersonic Legend/);
  assert.match(html, /Ranked seasons/);
  assert.doesNotMatch(html, /Tournaments/);
  assert.match(html, /--inv-title-glow:#FF2800/);
  assert.match(html, /class="inv-title-equipped"/);
  const garage = ctx.window.__rlcCareerGarage;
  state.rlcInventory.social = { requests: [{ id: 'zen', name: 'Zen', status: 'pending', revision: 6 }], friends: [] };
  const firstZenSnapshot = await garage.snapshot();
  const zenRow = firstZenSnapshot.findIndex(row => row[0] === 'friend-request');
  assert.deepEqual(Array.from(firstZenSnapshot[zenRow]), ['friend-request', 'Zen', 'zen', 6]);
  state.rlcInventory.social.requests[0].revision = 7;
  assert.equal(await garage.dispatch('accept-friend', zenRow), 'Choose the action again.');
  const latestZenSnapshot = await garage.snapshot();
  assert.deepEqual(Array.from(latestZenSnapshot[zenRow]), ['friend-request', 'Zen', 'zen', 7]);
  assert.equal(await garage.dispatch('accept-friend', zenRow), '');
  assert.ok(actions.some(([request]) => request.text === JSON.stringify({ type: 'accept-friend', id: 'zen' })));
  state.rlcInventory.owned['wheels:1580:12'] = true;
  state.rlcInventory.extraLoot = { ...state.rlcInventory.extraLoot, 'wheels:1580:12': 'Zomba (Titanium White)' };
  state.rlcInventory.shop = { credits: 1000, budget: 100, revision: 3,
    pack: { budgetCost: 1000, amount: 1000 }, offers: [{ id: 1580, label: 'Zomba', owned: false, cost: 1000 }] };
  state.rlcInventory.testContainers = [
    { id: 104, label: 'Configured drop', quantity: 1, hash: 123 },
    { id: 133, label: 'Preview-only drop', quantity: 4, hash: 4000000000 },
    { id: 134, label: 'Empty drop', quantity: 0, hash: 125 },
  ];
  state.rlcInventory.containerLootAvailable = [104, 134];
  const snapshot = await garage.snapshot();
  const nativeTitle = snapshot.find(row => row[0] === 'title' && row[6] === 'id:RankedSeasonReward_21_22') ||
    snapshot.find(row => row[0] === 'title' && row[6]);
  assert.ok(nativeTitle);
  const paintedRow = snapshot.findIndex(row => row[0] === 'equip' && row[3] === 'wheels:1580:12');
  assert.ok(paintedRow >= 0);
  assert.equal(await garage.dispatch('equip', paintedRow), '');
  assert.ok(actions.some(([request]) => request.text === JSON.stringify({ type: 'equip', slot: 'wheels', id: 1580, paint: 12 })));
  const creditRow = snapshot.findIndex(row => row[0] === 'shop-credits');
  const shopRow = snapshot.findIndex(row => row[0] === 'shop-buy');
  assert.ok(creditRow >= 0 && shopRow >= 0);
  assert.equal(snapshot[creditRow][3], 3);
  assert.equal(await garage.dispatch('shop-buy', snapshot[shopRow][6], 2), 'Choose the action again.');
  assert.equal(await garage.dispatch('shop-buy', snapshot[shopRow][6], 3), '');
  assert.equal(await garage.dispatch('shop-buy', snapshot[shopRow][6], { revision: 3, quantity: 5 }), '');
  assert.equal(await garage.dispatch('shop-credits', creditRow, 3), '');
  assert.ok(actions.some(([request]) => request.text === JSON.stringify({ type: 'shop-buy', revision: 3,
    id: 1580, offer: 1580, paint: 0, expires: 0, price: 1000 })));
  assert.ok(actions.some(([request]) => request.text === JSON.stringify({ type: 'shop-buy', revision: 3,
    id: 1580, offer: 1580, paint: 0, expires: 0, price: 1000, quantity: 5 })));
  assert.ok(actions.some(([request]) => request.text === JSON.stringify({ type: 'shop-credits', revision: 3 })));
  const boostRow = snapshot.findIndex(row => row[0] === 'equip' && row[3] === 'boost:32');
  assert.ok(boostRow >= 0);
  assert.equal(snapshot[boostRow][2], '1');
  assert.equal(snapshot[boostRow][4], '1');
  assert.equal(await garage.dispatch('favorite', boostRow, false), '');
  assert.ok(actions.some(([request]) => request.text ===
    JSON.stringify({ type: 'favorite', slot: 'boost', id: 32, enabled: false })));
  assert.equal(await garage.dispatch('equip', boostRow), '');
  assert.ok(actions.some(([request]) => request.day === 'rlc-inventory/v1' &&
    request.text === JSON.stringify({ type: 'equip', slot: 'boost', id: 32 })));
  const caseRow = snapshot.findIndex(row => row[0] === 'open-container' && row[3] === 104);
  assert.ok(caseRow >= 0);
  assert.deepEqual(Array.from(snapshot[caseRow]), ['open-container', 'Configured drop', '0', 104, 123, '1']);
  const previewOnlyRow = snapshot.findIndex(row => row[0] === 'open-container' && row[3] === 133);
  assert.deepEqual(Array.from(snapshot[previewOnlyRow]), ['open-container', 'Preview-only drop', '0', 133, 4000000000, '0']);
  assert.ok(snapshot.some(row => row[0] === 'crate-stock' && row[1] === 4000000000 && row[2] === 4));
  assert.ok(!snapshot.some(row => row[0] === 'open-container' && row[3] === 134));
  for (const action of ['open-container', 'open-container-native']) {
    const calls = actions.length;
    assert.equal(await garage.dispatch(action, previewOnlyRow, 133), 'This drop has no reward pool.');
    assert.equal(actions.length, calls);
  }
  assert.equal(await garage.dispatch('open-container', caseRow, 133), 'Choose the action again.');
  assert.equal(await garage.dispatch('open-container', caseRow, 104), '');
  assert.equal(await garage.dispatch('open-container-native', caseRow, 133), 'Choose the action again.');
  assert.equal(await garage.dispatch('open-container-native', caseRow, 104), '');
  assert.ok(actions.some(([request]) => request.text === JSON.stringify({ type: 'open-container-native', id: 104 })));
  assert.ok(actions.some(([request]) => request.day === 'rlc-inventory/v1' &&
    request.text === JSON.stringify({ type: 'open-container', id: 104 })));
  const receiptRow = snapshot.findIndex(row => row[0] === 'receipt' && row[4] === 32);
  assert.ok(receiptRow >= 0);
  assert.equal(await garage.dispatch('receipt', receiptRow), '');
  state.rlcInventory.purchaseReceipts.push(
    { number:20, batch:20, product:32, label:'First' },
    { number:21, batch:20, product:32, label:'Second' },
  );
  await garage.snapshot();
  state.rlcInventory.purchaseReceipts=state.rlcInventory.purchaseReceipts.filter(row=>row.number!==20);
  assert.equal(await garage.dispatch('receipt-batch',20,true),'');
  assert.ok(actions.some(([request]) => request.text ===
    JSON.stringify({ type:'ack-purchase-batch',number:21,batch:20,all:true })));
  state.rlcInventory.testContainers[0].quantity = 0;
  assert.equal(await garage.dispatch('title-key',0,nativeTitle[6]),'');
  assert.equal(await garage.dispatch('title-key',0,'unowned:title'),'Choose the action again.');
  assert.ok(actions.some(([request]) => request.text === JSON.stringify({ type:'title',key:nativeTitle[6] })));
  assert.ok(actions.some(([request]) => request.day === 'rlc-inventory/v1' &&
    request.text === JSON.stringify({ type: 'ack-purchase', number: 1 })));
  assert.ok(JSON.parse(JSON.stringify(state)).rlcInventory.purchaseReceipts.some(receipt => receipt.number === 1));
  assert.equal(act('ack-purchase', { number: 1 }).ok, true);
  assert.ok(!(await garage.snapshot()).some(row => row[0] === 'receipt' && row[3] === 1));
  console.log('Club budget, owned items, fixed pagination, colors, titles and match handoff passed.');
}

async function testThumbnails() {
  const calls = [];
  const sent = [];
  const png = Buffer.from('89504e470d0a1a0a', 'hex');
  const load = createThumbnailLoader((id, image, paints) => sent.push([id, image, paints]), async url => {
    calls.push(url);
    if (url.endsWith('/32')) return { ok: true, json: async () => ({ id: 32, thumbnail_url: '/thumbnails/boost_alpha.png', Paints: [{ id: 99, label: 'Crimson' }] }) };
    if (url.endsWith('/35')) return { ok: true, json: async () => ({ id: 35, thumbnail_url: 'https://elsewhere.invalid/test.png' }) };
    return new Response(png, { headers: { 'content-type': 'image/png' } });
  });
  await load([32, 35]);
  await load([32]);
  assert.equal(calls.length, 3);
  assert.equal(sent.length, 2);
  assert.match(sent[0][1], /^data:image\/png;base64,/);
  assert.deepEqual(sent[0][2], ['Crimson']);
  console.log('Thumbnail origin, PNG, local data URI and cache verified.');
}

async function testCameraBridge() {
  const directory = fsNative.mkdtempSync(path.join(os.tmpdir(), 'career-camera-test-'));
  const data = path.join(directory, 'data', 'rlcareermode');
  const cfg = path.join(directory, 'cfg', 'plugins.cfg');
  const dll = path.join(directory, 'plugins', 'rlcareercameras.dll');
  const matchData = path.join(data, 'inventory-cameras.tsv');
  const timeoutFile = path.join(data, 'talk', 'timeout-ok.json');
  for (const folder of [data, path.dirname(cfg), path.dirname(dll), path.dirname(timeoutFile)]) fsNative.mkdirSync(folder, { recursive: true });
  fsNative.writeFileSync(cfg, 'plugin load rlcareermode\r\n');
  if (process.env.RLC_TEST_PREVIOUS_CAMERA_DLL) fsNative.copyFileSync(process.env.RLC_TEST_PREVIOUS_CAMERA_DLL,dll);
  const fs = { ...fsNative };
  const names = ['', 'zen', 'Vatira', 'Atow.', 'Unknown bot', 'Daniel', 'BeastMode', 'You'];
  const engine = {
    setDayNote() {},
    sideLineup: () => [1, 2, 3],
    userSideId: () => 1,
    teamById: (_, id) => ({ id }),
    lineupFor: () => [4, 5, 6],
    playerById: (_, id) => ({ name: names[id], real: id !== 7 })
  };
  const state = { userPlayerId: 7 };
  const fixture = { id: 9, stage: 'final', homeId: 1, awayId: 2, games: [], bestOf: 7, homeWins: 1, awayWins: 2, spectating: true };
  const lockerFile = path.join(data, 'locker.txt');
  const fakePlugin = Buffer.from('camera plugin');
  let finishLookup;
  const quickChat = [];
  const lookup = names => {
    assert.deepEqual(names, ['Unknown bot']);
    return new Promise(resolve => { finishLookup = resolve; });
  };
  assert.equal(installCameraBridge(engine, fs, path, cameraProfiles, fakePlugin.toString('base64'), lookup,
    false, {}, undefined, undefined, undefined, undefined,
    () => ['OPEN', 'NA', 'GRAND FINAL'],false,(_dir, muted) => quickChat.push(muted),undefined,undefined,
    (_state,match)=>match.games.length===0), 'installed');
  engine.sideLineup.rlcInstallCamera(data);
  assert.deepEqual(fs.readFileSync(dll), fakePlugin);
  engine.sideLineup(state, fixture);
  fs.writeFileSync(timeoutFile,JSON.stringify({matchId:'9',game:1,allow:false}));
  assert.equal(JSON.parse(fs.readFileSync(timeoutFile,'utf8')).allow,true);
  fs.writeFileSync(lockerFile, '\n');
  const first = fs.readFileSync(matchData, 'utf8');
  assert.match(first, /^\S+-9-0 \d+ 6 1 7 1 2\n/);
  assert.match(first, /\nzen\t110\t100\t-3\t270\t0\.35\t4\t1\.4\n/);
  assert.match(first, /\nAtow\.\t110\t100/);
  assert.match(first, /\nUnknown bot\n/);
  assert.match(first, /OPEN \| NA \| PLAYOFFS \| GRAND FINAL\n0\n$/);
  assert.deepEqual(fs.readFileSync(dll), fakePlugin);
  fs.writeFileSync(lockerFile, '\n');
  assert.equal(fs.readFileSync(matchData, 'utf8'), first);
  assert.equal(fs.readFileSync(cfg, 'utf8').match(/plugin load rlcareercameras/g).length, 1);
  finishLookup(new Map([['Unknown bot', [110, 100, -3, 250, 0.5, 5, 1]]]));
  await new Promise(resolve => setImmediate(resolve));
  const updated = fs.readFileSync(matchData, 'utf8');
  assert.match(updated, /^\S+-9-0\.1 \d+ 6 1 7 1 2\n/);
  assert.match(updated, /Unknown bot\t110\t100\t-3\t250\t0\.5\t5\t1/);
  fixture.games.push({});
  fs.writeFileSync(timeoutFile,JSON.stringify({matchId:'9',game:2,allow:true}));
  assert.equal(JSON.parse(fs.readFileSync(timeoutFile,'utf8')).allow,false);
  fs.writeFileSync(lockerFile, '\n');
  assert.match(fs.readFileSync(matchData, 'utf8'), /^\S+-9-1 \d+ 6 2 7 1 2\n/);
  fixture.spectating = false;
  fs.writeFileSync(lockerFile, '\n');
  assert.equal(fs.readFileSync(matchData, 'utf8'), '');
  const players = names.slice(1).map(name => ({ name }));
  for (const size of [1, 2, 3]) {
    const home = [players.at(-1), ...players.slice(0, size - 1)];
    const away = players.slice(3, 3 + size);
    engine.setDayNote.rlcRankedMatch = () => ({ fixture, home, away });
    fs.writeFileSync(lockerFile, '\n');
    const [header, ...lines] = fs.readFileSync(matchData, 'utf8').split('\n');
    assert.match(header, new RegExp(`^\\S+-9-0 \\d+ ${2 * size - 1} 1 1 0 0 ranked$`));
    assert.deepEqual(lines.slice(0, 2 * size - 1), [...home.slice(1), ...away].map(player => player.name));
    assert.equal(quickChat.at(-1), false);
  }
  assert.equal(cameraProfiles.profiles.length, 41);
  assert.ok(cameraProfiles.profiles.every(([, ...values]) => values.length === 7 && values.every(Number.isFinite)));
  console.log('Spectator profiles, handle matching, fallback, game rollover and normal match isolation passed.');
}

async function testLiquipedia() {
  const directory = fsNative.mkdtempSync(path.join(os.tmpdir(), 'career-camera-cache-test-'));
  const file = path.join(directory, 'camera-cache.json');
  const requests = [];
  const wikitext = '{{Camera settings table\n|date=2026-09-14\n|fov=110\n|distance=265\n|height=100\n' +
    '|angle=-3.0\n|stiffness=0.35\n|swivelspeed=4.00\n|transitionspeed=1.40\n|ref={{cite|x=y}}\n}}';
  const fetcher = async (url, options) => {
    const query = new URL(url);
    requests.push(query.searchParams.get('titles'));
    assert.equal(query.pathname, '/rocketleague/api.php');
    assert.match(options.headers['User-Agent'], /github\.com\/ettygdev/);
    return {
      ok: true,
      json: async () => ({ query: {
        redirects: [{ from: 'Sample alias', to: 'Sample' }],
        pages: [{ title: 'Sample', revisions: [{ slots: { main: { content: wikitext } } }] }, { title: 'Unlisted', missing: true }]
      } })
    };
  };
  const lookup = createLiquipediaCameraLookup(file, fsNative, fetcher);
  assert.deepEqual(await lookup(['Sample alias', 'Unlisted']), new Map([['Sample alias', [110, 100, -3, 265, 0.35, 4, 1.4]]]));
  const cached = createLiquipediaCameraLookup(file, fsNative, fetcher);
  assert.deepEqual(await cached(['Sample alias', 'Unlisted']), new Map([['Sample alias', [110, 100, -3, 265, 0.35, 4, 1.4]]]));
  assert.deepEqual(requests, ['Sample alias|Unlisted']);
  console.log('Authorized Liquipedia API lookup, redirect resolution, valid settings and cached misses passed.');
}
testUi().then(testThumbnails).then(testCameraBridge).then(testLiquipedia)
  .catch(error => { console.error(error); process.exitCode = 1; });

async function testBroadcastIntermission() {
  const assert = require('node:assert/strict');
  const { installBroadcastResult } = require('./src/broadcast.cjs');
  const fixture = { id: 42, eventId: 8, stage: 'final', homeId: 1, awayId: 2, games: [], bestOf: 5 };
  const players = Array.from({ length: 6 }, (_, index) => ({ name: 'Bot ' + index, team: index < 3 ? 0 : 1, score: index }));
  const rendered = [];
  const launches = [];
  const view = new Map();
  const hubWindow = { show: () => launches.push('hub') };
  class CardWindow {
    webContents = { executeJavaScript: async script => {
      if (script.startsWith('render(')) {
        rendered.push(JSON.parse(script.slice(7, -1)));
        return true;
      }
      assert.equal(script, 'cardTrack()');
      return { w: 400, h: 7 };
    } };
  }
  const curtain = {
    raise: () => 17, lower: () => undefined,
    renderHub: async options => new options.BrowserWindow().webContents.executeJavaScript('cardTrack()')
  };
  const injector = { prepare: async () => launches.push('prepare') };
  const rcon = { send: async () => launches.push('arm') };
  const engine = {
    userSideId: () => 2,
    teamById: (_, id) => ({ name: id === 1 ? 'Home' : 'Away', logo: id === 1 ? 'home.png' : 'away.png' }),
    applyUserResult(_, item, report) {
      if (report.abandoned) return { error: true };
      item.games.push({ homeGoals: 1, awayGoals: 2, overtime: true, reported: { players: report.players } });
      return { seriesOver: !!report.final };
    }
  };
  const install = () => installBroadcastResult(engine, curtain, injector, rcon, 'render(', 35,
    (dir, id, game) => dir === 'curtain' && id === '42' && game === 1 ? 62 : undefined,
    { write: (_, file, data) => view.set(file, data), read: (_, file) => view.get(file) },
    hubWindow, 85);
  assert.equal(install(), 'installed');
  assert.equal(install(), 'already-installed');
  const first = { dir: 'curtain', matchId: 42, game: 1, spec: {}, seat: 'watch' };
  const card = { dir: 'curtain', at: 17, kind: 'game', fxId: 42, next: 2, BrowserWindow: CardWindow };
  curtain.raise(first);
  await injector.prepare({ current: () => true });
  assert.deepEqual(launches.splice(0), ['prepare']);
  const career = { events: [{ id: 8, name: 'Open 1', regionId: 'europe' }], regions: [{ id: 'europe', short: 'EU' }] };
  assert.deepEqual(engine.applyUserResult(career, fixture, { players }), { seriesOver: false });
  curtain.raise({ ...first, spec: null });
  const starting = injector.prepare({ current: () => true });
  const arming = rcon.send(['rlcareer_arm 42 spectate']);
  await curtain.renderHub({ ...card, query: { talk: 'offer' } });
  assert.equal(rendered.length, 0);
  await curtain.renderHub(card);
  assert.deepEqual(rendered[0].sides.map(side => [side.name, side.goals]), [['Away', 2], ['Home', 1]]);
  assert.deepEqual(rendered[0].history, [0]);
  assert.equal(rendered[0].overtimeSeconds, 62);

  assert.deepEqual([rendered[0].event, rendered[0].region, rendered[0].phase, rendered[0].round],
    ['Open 1', 'EU', 'Playoffs', 'Final']);
  assert.deepEqual(rendered[0].sides.map(side => side.logo), ['away.png', 'home.png']);
  assert.equal(rendered[0].sides[0].players[2].score, 2);
  assert.deepEqual(launches, []);
  await Promise.all([starting, arming]);
  assert.deepEqual(launches.splice(0), ['prepare', 'arm']);
  fixture.stage = 'swiss round 3';
  engine.applyUserResult(career, fixture, { players: players.slice(0, 3) });
  curtain.raise({ ...first, spec: null, game: 2 });
  await curtain.renderHub({ ...card, next: 3 });
  assert.deepEqual(rendered[1].sides[1].players, [{}, {}, {}]);
  assert.deepEqual([rendered[1].phase, rendered[1].round], ['Swiss Stage', 'round 3']);
  const cancelled = injector.prepare({ current: () => true });
  curtain.lower(first.dir);
  assert.equal(await cancelled, false);
  assert.deepEqual(launches, []);
  engine.applyUserResult({}, fixture, { players, final: true });
  curtain.raise({ ...first, spec: null, game: 3, seat: null });
  assert.match(view.get('inventory-result-view.txt'), /-42-2 waiting \d+$/);
  hubWindow.show();
  const closing = rcon.send(['rcon_refresh_allowed', 'unreal_command "exit"']);
  await curtain.renderHub({ ...card, kind: 'series' });
  assert.match(view.get('inventory-result-view.txt'), /-42-2 card \d+$/);
  assert.deepEqual(launches, []);
  assert.equal(rendered.length, 3);
  assert.equal(rendered[2].seriesOver, true);
  assert.equal(rendered[2].overtimeSeconds, undefined);
  assert.deepEqual(rendered[2].history, [0, 0, 0]);
  await injector.prepare({ current: () => true });
  assert.deepEqual(launches, ['prepare']);
  await new Promise(resolve => setTimeout(resolve, 25));
  assert.match(view.get('inventory-result-view.txt'), /-42-2 card \d+$/);
  assert.deepEqual(launches, ['prepare']);
  await closing;
  assert.match(view.get('inventory-result-view.txt'), /-42-2 released \d+$/);
  assert.deepEqual(launches, ['prepare', 'arm']);
  curtain.lower(first.dir);
  assert.deepEqual(launches, ['prepare', 'arm', 'hub']);
  console.log('Broadcast: kickoff, team talks, loading bar, delayed launch, cancellation and series finish passed.');
}

testBroadcastIntermission().catch(error => { console.error(error); process.exitCode = 1; });

async function testCareerExtras() {
  const assert = require('node:assert/strict');
  const { installCareerExtras } = require('./src/career-extras.cjs');
  const players = { 1: { name: 'Coach', isUser: true }, 2: { name: 'Blue Bot', age: 23 }, 3: { name: 'Orange Bot', age: 17 } };
  const state = { currentDate: '2026-11-23', userPlayerId: 1 };
  const fixture = { homeId: 10, awayId: 20, stage: 'final', bestOf: 5, homeWins: 2, awayWins: 2, games: [] };
  const engine = {
    sideLineup: () => [1, 2], lineupFor: () => [3], playerById: (_, id) => players[id],
    userSideId: () => 10, teamById: (_, id) => ({ id }), talkBoostFor: () => 7,
    applyUserResult(_, match, report) { match.games.push({ reported: report }); return {}; }
  };
  let shortcut = '';
  let proxyArgs;
  const launch = { launchEpicToMenu: opts => opts.spawnGame('RocketLeague.exe', '-nomovie') };
  const scorebug = { capture: (_, html) => html };
  installCareerExtras(engine, launch, { render() {} }, scorebug, async () => shortcut, () => {},
    (...args) => { proxyArgs = args; }, () => 6);
  engine.sideLineup(state, fixture);
  const fresh = engine.talkBoostFor(fixture, 2);
  assert.equal(engine.talkBoostFor(fixture, 1), 7);
  assert.ok(fresh < 7);
  engine.applyUserResult(state, fixture, { overtime: true, players: [{ name: 'Blue Bot' }, { name: 'Orange Bot' }] });
  assert.equal(state.rlcMatchFatigue[2].load, 3);
  assert.equal(state.rlcMatchFatigue[3].load, 3);
  assert.ok(engine.talkBoostFor(fixture, 2) < fresh);
  state.currentDate = '2026-11-24';
  assert.equal(engine.talkBoostFor(fixture, 2), fresh);
  assert.equal(await launch.launchEpicToMenu({ current: () => true, spawnGame: () => 'native' }), 'native');
  shortcut = '12345678901234567890';
  await launch.launchEpicToMenu({ current: () => true });
  assert.deepEqual(proxyArgs.slice(0, 3), [shortcut, 'RocketLeague.exe', '-nomovie']);
  assert.match(scorebug.capture(null, '<head></head>', 1, 1, 'data/curtain/1/_render.html'), /repeating-linear-gradient/);
  assert.equal(scorebug.capture(null, '<head></head>', 1, 1, 'data/scorebug/1/_render.html'), '<head></head>');
  console.log('Career form, recovery, Steam preference and initial loading scope passed.');
}
testCareerExtras().catch(error => { console.error(error); process.exitCode = 1; });

async function testVersionNotice() {
  const assert = require('node:assert/strict');
  const { compareVersions, latestCareerRelease, modifierFileVersion, versionNotices } = require('./src/version-check.cjs');
  assert.equal(compareVersions('v0.4.27', '0.3.12'), 1);
  assert.equal(compareVersions('0.4.9', 'v0.4.10'), -1);
  assert.equal(compareVersions('0.8.0', 'v0.8.0'), 0);
  assert.equal(await latestCareerRelease(async () => ({ ok: false }), async () => 'v0.3.12'), '0.3.12');
  assert.equal(await latestCareerRelease(async () => { throw Error(); }), null);
  assert.equal(modifierFileVersion(Buffer.alloc(12), () => {}), null);
  assert.equal(compareVersions('0.2.0-beta.37','v0.2.0-beta.36'),1);
  assert.equal(compareVersions('0.2.0','0.2.0-beta.36'),1);
  assert.equal(compareVersions('0.2.0-beta.9','0.2.0-beta.36'),-1);
  assert.equal(compareVersions('unknown','0.2.0-beta.36'),null);
  assert.deepEqual(versionNotices('0.11.8','0.11.7','0.2.0-beta.36',true,'0.14.0'),[]);
  assert.deepEqual(versionNotices('0.11.8',null,'0.2.0-beta.35',false,null),[]);
  assert.deepEqual(versionNotices('0.11.8','0.11.9','v0.2.0-beta.37',true,'0.15.0'),[
    {type:'update',current:'0.11.8',available:'0.11.9'},
    {type:'modifier',current:'0.15.0',tested:'0.14.0'},
    {type:'hub',current:'v0.2.0-beta.37',tested:'0.2.0-beta.36'}
  ]);
  console.log('Release fallback, Modifier compatibility and Hub beta version warnings passed.');
}
testVersionNotice().catch(error => { console.error(error); process.exitCode = 1; });

async function testIntermissionHandoff() {
  const assert = require('node:assert/strict');
  const { installBroadcastResult } = require('./src/broadcast.cjs');
  const files = new Map();
  const io = { read: (_, file) => files.get(file), write: (_, file, data) => files.set(file, data) };
  const fixture = { id: 9, games: [], homeId: 1, awayId: 2 };
  const engine = { userSideId: () => 1, teamById: (_, id) => ({ name: String(id) }),
    applyUserResult(_, item) { item.games.push({ homeGoals: 2, awayGoals: 1 }); return {}; } };
  let lowered = 0, captured = 0, on = true;
  const curtain = { raise: () => 22, readState: () => ({ at: 22, on }),
    lower() { if (on) { on = false; lowered++; } }, async renderHub() { captured++; } };
  const injector = { prepare: async () => 'started' };
  installBroadcastResult(engine, curtain, injector, { send() {} }, 'render(', 500, undefined, io);
  engine.applyUserResult({}, fixture, {});
  curtain.raise({ dir: 'curtain', spec: null, seat: 'play', matchId: 9, game: 1 });
  const session = process.env.RLC_INVENTORY_LAUNCH_TOKEN || String(process.pid);
  const [musicCue, expires] = files.get('inventory-intermission-music.txt').split(' ');
  assert.equal(musicCue, 'postmatch-' + session + '-9-0');
  assert.ok(Number(expires) > Date.now() + 24000);
  assert.equal(files.has('inventory-result-snapshot.tsv'), false);
  files.set('inventory-result-snapshot.tsv', session + '-9-0 ' + Date.now() + ' 2 1 0 0');
  setTimeout(() => { files.set('inventory-result-native.txt', session + '-9-0 ' + Date.now()); }, 70);
  assert.deepEqual(await curtain.renderHub({ dir: 'curtain', kind: 'game', at: 22, fxId: 9, next: 2 }),
    { ready: true, shown: false });
  assert.equal(lowered, 1);
  assert.equal(captured, 0);
  assert.match(files.get('inventory-result-view.txt'), /-9-0 native \d+$/);
  const [key, start, deadline] = files.get('inventory-intermission.txt').split(' ');
  assert.equal(key, session + '-9-0');
  assert.equal(Number(deadline) - Number(start), 500);
  let started = false;
  const launch = injector.prepare({ current: () => true }).then(result => { started = true; return result; });
  await new Promise(resolve => setTimeout(resolve, 45));
  assert.equal(started, false);
  assert.equal(await launch, 'started');
  assert.ok(Date.now() < Number(deadline), 'the arena should start loading before the reveal');
  files.set('inventory-arena-ready.txt', session + '-9-1 ' + Date.now());
  curtain.lower('curtain');
  assert.match(files.get('inventory-result-view.txt'), /-9-0 native \d+$/);
  await new Promise(resolve => setTimeout(resolve, Math.max(0, Number(deadline) - Date.now() + 25)));
  assert.match(files.get('inventory-result-view.txt'), /-9-0 closed \d+$/);
  assert.equal(files.get('inventory-intermission.txt'), '');
  console.log('The arena can load early while the scoreboard stays through the reveal deadline.');
}
testIntermissionHandoff().catch(error => { console.error(error); process.exitCode = 1; });

async function testQuickChatPresets() {
  const assert = require('node:assert/strict');
  const { installQuickChat, installQuickChatUi, quickChatCatalog } = require('./src/quick-chat.cjs');
  const fs = require('node:fs'), path = require('node:path'), os = require('node:os');
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'rlc-qc-'));
  const curtain = { renderHub() {}, render() {}, lower() {} };
  const engine = { setDayNote() {} };
  const legacy = { enabled: false, music: false, bindings: ['demo', 'arbitrary text', 'center'] };
  const publish = await installQuickChat(engine, curtain, fs, path, async () => legacy, quickChatCatalog);
  const readConfig = () => fs.readFileSync(path.join(dir, 'inventory-quick-chat.tsv'), 'utf8');
  publish(dir);
  const config = readConfig().trimEnd().split('\n');
  assert.match(config[0], /^\S+ 1 1 /);
  assert.equal(config.length, 17);
  assert.equal(config[9], "defend\tDefend?");
  assert.equal(config[1], 'demo\tBump the defender!');
  assert.equal(config[2], 'go\tGo for it!');

  const listeners = {};
  let saved = JSON.stringify(legacy);
  const context = require('node:vm').createContext({
    catalog: quickChatCatalog, tab:'rlc-quick-chat', topbarHtml:() => '', tabInnerHtml:() => '',
    localStorage:{ getItem:() => saved, setItem:(_key, value) => { saved = value; } },
    document:{ createElement:() => ({}), head:{ append() {} },
      addEventListener:(event, listener) => { listeners[event] = listener; } },
    window:{ hub:{ setDayNote:async ({day,text}) => engine.setDayNote({},day,text) } }
  });
  require('node:vm').runInContext('(' + installQuickChatUi.toString() + ')(catalog)',context);
  assert.match(context.tabInnerHtml(), /name="enabled" type="checkbox" checked/);
  const form = { id:'rlc-quick-chat-form', querySelector:() => null };
  listeners.change({ target:{ name:'enabled', checked:false, form } });
  assert.equal(JSON.parse(saved).coordinationEnabled, false);
  assert.doesNotMatch(context.tabInnerHtml(), /name="enabled" type="checkbox" checked/);
  assert.match(readConfig(), /^\S+ 0 1 /);
  engine.setDayNote({}, 'rlc-quick-chat/v1', '{"botCalls":false}');
  publish(dir);
  assert.match(readConfig(), /^\S+ 0 0 /);
  assert.match(readConfig(), /demo\tBump the defender!/);
  for (const [preferences, expected] of [[{},1],[JSON.parse(saved),0]]) {
    const newEngine = { setDayNote() {} };
    const start = await installQuickChat(newEngine, { ...curtain }, fs, path, async () => preferences, quickChatCatalog);
    start(dir);
    assert.equal(Number(readConfig().split(' ')[1]),expected);
  }
  fs.writeFileSync(path.join(dir, 'inventory-timeout.wav'), '');
  curtain.renderHub({ dir: path.join(dir, 'curtain'), kind: 'game', fxId: 1, next: 2 });
  assert.equal(fs.readFileSync(path.join(dir, 'inventory-music.txt'), 'utf8'), '');
  curtain.renderHub({ dir: path.join(dir, 'curtain'), kind: 'game', fxId: 1, next: 2, query: { talk: 'offer' } });
  assert.match(fs.readFileSync(path.join(dir, 'inventory-music.txt'), 'utf8'), /^timeout-.*-1-2 /);
  curtain.lower(path.join(dir, 'curtain'));
  assert.equal(fs.readFileSync(path.join(dir, 'inventory-music.txt'), 'utf8'), '');
  fs.rmSync(dir, { recursive:true, force:true });
  console.log('Quick Chat defaults, saved opt-out, presets and timeout-only music cue passed.');
}
testQuickChatPresets().catch(error => { console.error(error); process.exitCode = 1; });

async function testEarlyPostmatchFrame(useFallback = false) {
  const assert = require('node:assert/strict');
  const fs = require('node:fs'), path = require('node:path'), os = require('node:os');
  const { installPostmatchFrame } = require('./src/postmatch-frame.cjs');
  const { EventEmitter } = require('node:events');
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'rlc-result-'));
  const events = [];
  let complete;
  const published = new Promise(resolve => { complete = resolve; });
  const observedFs = Object.create(fs);
  observedFs.renameSync = (from, to) => {
    fs.renameSync(from, to);
    if (to.endsWith('inventory-result-frame.txt')) complete();
  };
  const hubWindow = new EventEmitter();
  let closed = false;
  class OffscreenWindow {
    isDestroyed() { return closed; }
    destroy() { closed = true; }
    loadURL() { events.push('warm'); return Promise.resolve(); }
    setContentSize(w, h) { events.push([w, h]); }
    webContents = {
      executeJavaScript: async code => {
        if (code.startsWith('(function fallbackScoreboard')) {
          assert.equal(useFallback, true);
          return { png: 'data:image/png;base64,' + Buffer.from('fallback').toString('base64'),
            metrics: [1920, 1080, 718, 672, 483, 9] };
        }
        if (code.startsWith('render(')) {
          events.push(JSON.parse(code.slice(7, -1)));
          return true;
        }
        return [1920, 1080, 718, 672, 483, 9];
      },
      capturePage: (() => {
        let attempts = 0;
        return async () => {
          const pixels = Buffer.alloc(48 * 27 * 4, 255);
          if (++attempts > 1 && !useFallback) {
            for (let i = 0; i < pixels.length - 224; i += 4) pixels.fill(12, i, i + 3);
          }
          return { isEmpty: () => false, toBitmap: () => pixels,
            toPNG: () => Buffer.from(attempts === 1 ? 'blank' : 'frame') };
        };
      })()
    };
  }
  const injected = require('node:vm').runInNewContext('(' + installPostmatchFrame.toString() + ')',
    { Buffer, setTimeout, setInterval, clearInterval, Date });
  const prepare = injected(OffscreenWindow, observedFs, path, 'render(', {}, hubWindow);
  prepare(dir, { token: 'career-3451-1', expires: Date.now() + 2000, series: [2, 5, 0, 1],
    presentation: ['Gentle Mates\t', 'Ninjas in Pyjamas\t'], history: [1], header: 'OPEN 3 | EU | PLAYOFFS' });
  assert.deepEqual(events, ['warm']);
  const at = Date.now();
  fs.writeFileSync(path.join(dir, 'inventory-result-snapshot.tsv'),
    'career-3451-1 ' + at + ' 0 2 1 14\n0\tVatira\t121\t0\t0\t2\t3\t0\n');
  let timer;
  try {
    await Promise.race([published, new Promise((_, reject) => { timer = setTimeout(() => reject(Error('Missing frame')), 2200); })]);
    const [token, filename, ...track] = fs.readFileSync(path.join(dir, 'inventory-result-frame.txt'), 'utf8').split(' ');
    assert.equal(token, 'career-3451-1');
    assert.equal(filename, 'inventory-result-career-3451-1-' + at + '.png');
    assert.equal(fs.readFileSync(path.join(dir, filename), 'utf8'), useFallback ? 'fallback' : 'frame');
    assert.deepEqual(track.map(Number), [1920, 1080, 718, 672, 483, 9]);
    assert.deepEqual(events[2].history, [1, 1]);
    assert.equal(events[2].seriesOver, false);
    assert.equal(events[2].sides[0].players[0].name, 'Vatira');
    assert.equal(events[2].overtimeSeconds, 14);
    hubWindow.emit('closed');
    assert.equal(closed, true);
    console.log('The warm renderer publishes the original result layout from the first game snapshot.');
  } finally {
    clearTimeout(timer);
  }
}
Promise.all([testEarlyPostmatchFrame(), testEarlyPostmatchFrame(true)]).catch(error => { console.error(error); process.exitCode = 1; });

function testComposure() {
  const assert = require('node:assert/strict');
  const { installComposure } = require('./src/composure.cjs');
  const rookie = { id: 1, name: 'Rookie', age: 17, rating: 66, teamId: 10 };
  const veteran = { id: 2, name: 'Veteran', age: 28, rating: 66, teamId: 10, career: { games: 140 } };
  const favorite = { id: 3, name: 'Favorite', age: 23, rating: 98, teamId: 20 };
  const youngChampion = {
    id: 4, name: 'Champion', real: true, age: 19, rating: 90, teamId: 20,
    titles: [{ k: 'worlds_champion', y: 2025 }, { k: 'major_finalist', y: 2026 }],
    rlcComposure: { base: 62, growth: 235, cap: 76, last: 20775 }
  };
  const teams = [{ id: 10, name: 'Academy', playerIds: [1, 2] }, { id: 20, name: 'Favorites', playerIds: [3] }];
  const state = { currentDate: '2026-11-23', players: [rookie, veteran, favorite, youngChampion], teams, userTeamId: 10 };
  const talk = { boostFor: () => 2 };
  const engine = {
    playerById: (s, id) => s.players.find(p => p.id === id),
    teamById: (s, id) => s.teams.find(t => t.id === id),
    migrateState() {}, userLineup() { return [1, 2]; },
    advance(s, fixture) { return talk.boostFor(fixture, rookie.id); },
    setDayNote: () => ({ original: true })
  };
  const pressure = installComposure(engine, talk);
  engine.migrateState(state);
  const baseline = rookie.rlcComposure.base;
  const key = 'rlc-composure/v1';
  assert.ok(veteran.rlcComposure.base > baseline);
  assert.ok(youngChampion.rlcComposure.base >= 80);
  assert.equal(youngChampion.rlcComposure.growth, 235);
  assert.equal(youngChampion.rlcComposure.last, 20775);
  assert.deepEqual(engine.setDayNote(state, key, 'sync'), { ok: true });
  assert.deepEqual(engine.setDayNote(state, key, 'sync'), { ok: false });
  assert.equal(engine.setDayNote(state, key, 'train:3').ok, false);
  assert.equal(engine.setDayNote(state, key, 'train:1').ok, true);
  assert.equal(engine.setDayNote(state, key, 'train:1').rlcError, 'cooldown');
  assert.deepEqual(engine.setDayNote(state, '2026-11-23', 'schedule'), { original: true });
  const saved = JSON.parse(JSON.stringify(state));
  saved.currentDate = '2026-11-30';
  engine.migrateState(saved);
  assert.equal(saved.players[0].rlcComposure.base, baseline);
  assert.equal(saved.players[0].rlcComposure.growth, rookie.rlcComposure.growth);
  assert.equal(engine.setDayNote(saved, key, 'train:1').ok, true);
  assert.equal(saved.players[0].rating, 66);
  const match = { stage: 'final', bestOf: 5, homeWins: 2, awayWins: 2, homeId: 10, awayId: 20 };
  assert.ok(pressure(state, match, rookie) > pressure(state, match, veteran));
  assert.ok(pressure(state, match, rookie) > pressure(state, { ...match, stage: 'swiss' }, rookie));
  assert.equal(engine.advance(state, match), 2 - pressure(state, match, rookie));
  assert.equal(talk.boostFor(match, 1), 2);
  saved.players[0].rlcComposure.growth = (saved.players[0].rlcComposure.cap - baseline) * 100;
  saved.currentDate = '2026-12-07';
  assert.equal(engine.setDayNote(saved, key, 'train:1').rlcError, 'cap');
  console.log('Composure migrated and persisted, sessions respect cooldown and cap, pressure applies in simulation.');
}
testComposure();

{
  const assert = require('node:assert/strict');
  const { installModBadge } = require('./src/version-badge.cjs');
  const badge = { style: {} };
  const hubBadge = { classList: { contains: () => false }, getBoundingClientRect: () => ({ height: 18, bottom: 22 }) };
  let modifierBadge, combined = false;
  const context = {
    window: { addEventListener() {} },
    document: {
      createElement: tag => tag === 'style' ? {} : badge,
      head: { appendChild() {} },
      documentElement: { classList: { toggle: (_, active) => { combined = active; } } },
      querySelector: selector => selector === '.mod-version-label' ? modifierBadge : hubBadge,
      body: { appendChild(node) { node.isConnected = true; } }
    },
    MutationObserver: class { constructor(callback) { this.callback = callback; context.update = callback; } observe() {} },
    requestAnimationFrame: callback => callback()
  };
  const run = require('node:vm').runInNewContext('(' + installModBadge.toString() + ')', context);
  assert.equal(run('0.9.15', true, '0.11.5'), 'installed');
  assert.equal(badge.textContent, 'Overhaul v0.9.15');
  assert.equal(badge.style.top, '26px');
  modifierBadge = { textContent: 'Modifier v0.11.5', getBoundingClientRect: () => ({ height: 16, bottom: 42 }) };
  context.update();
  assert.equal(badge.style.top, '26px');
  assert.equal(badge.textContent, 'Overhaul v0.9.15 + Modifier v0.11.5');
  assert.equal(combined, true);
  const { versionNotices } = require('./src/version-check.cjs');
  assert.deepEqual(versionNotices('0.9.15','0.9.14','0.2.0-beta.36',true,'0.11.5'),[]);
}
