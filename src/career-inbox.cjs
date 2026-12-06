'use strict';

function installCareerInbox(engine) {
  const note = engine?.setDayNote;
  if (!note || note.rlcCareerInbox) return;
  engine.setDayNote = Object.assign(function (state, key, text) {
    if (key !== 'rlc-inbox-read/v1') return note.apply(this, arguments);
    let ids;
    try { ids = JSON.parse(text); } catch { return { ok:false }; }
    if (!Array.isArray(state?.inbox) || !Array.isArray(ids) ||
        ids.length > state.inbox.length || !ids.every(Number.isSafeInteger)) return { ok:false };
    const selected = new Set(ids);
    for (const mail of state.inbox) {
      if (selected.has(mail.id)) mail.unread = false;
    }
    return { ok:true };
  }, note, { rlcCareerInbox:true });
}

function installCareerInboxUi() {
  if (typeof inboxPaneHtml !== 'function' || typeof decisionIds !== 'function' ||
      typeof window.hub?.setDayNote !== 'function' || document.getElementById('rlc-inbox-style')) return;
  const t = (en, fr) => /^fr\b/i.test(document.documentElement.lang) ? fr : en;
  const original = inboxPaneHtml;
  const currentMail = () => C().inbox || [];
  const informationIds = () => {
    const required = new Set(decisionIds());
    return currentMail().filter(mail => mail.unread && !required.has(mail.id)).map(mail => mail.id);
  };

  function deadline(mail) {
    const offerId = mail.data?.offerId;
    const groups = { offer_in:C().offersIn, fee_accepted:C().offersOut,
      career_offer:S.careerMove?.offers, career_reply:S.careerMove?.offers, intl_offer:S.intl?.offers };
    const offer = offerId == null ? null : groups[mail.type]?.find(item => item.id === offerId);
    for (const record of [offer, mail.data, mail]) {
      const value = [record?.expires, record?.expiresOn, record?.expiresAt, record?.expiry, record?.deadline, record?.dueDate]
        .find(date => typeof date === 'string' && /^\d{4}-\d{2}-\d{2}$/.test(date));
      if (value) return value;
    }
    return '';
  }

  inboxPaneHtml = function (...args) {
    const decisions = new Set(decisionIds());
    const mails = currentMail();
    if (!mails.some(mail => mail.id === inboxOpenId)) {
      inboxOpenId = mails.findLast(mail => decisions.has(mail.id))?.id ?? null;
    }
    const html = original.apply(this, args);
    const view = document.createElement('template');
    view.innerHTML = html;
    const list = view.content.querySelector('.ib-split > .ib-list');
    if (!list) return html;
    const byId = new Map(mails.map(mail => [String(mail.id), mail]));
    const actions = [], updates = [];
    for (const row of list.querySelectorAll('[data-action="inbox-open"][data-mid]')) {
      const mail = byId.get(row.dataset.mid);
      const required = decisions.has(mail?.id);
      (required ? actions : updates).push(row);
      const expires = required ? deadline(mail) : '';
      if (expires) {
        const date = document.createElement('div');
        date.className = 'rlc-inbox-deadline';
        date.textContent = t('Due', 'Échéance') + ' · ' + fmtDate(expires);
        row.querySelector('.ib-row-text')?.append(date);
      }
    }
    function addGroup(title, rows) {
      const head = document.createElement('div');
      head.className = 'rlc-inbox-group';
      const label = document.createElement('h3');
      label.textContent = title + ' · ' + rows.length;
      head.append(label);
      if (rows === updates) {
        const ids = informationIds();
        const button = document.createElement('button');
        button.type = 'button';
        button.className = 'btn sm ghost';
        button.dataset.rlcInboxRead = '';
        button.textContent = t('Mark updates as read', 'Marquer les infos comme lues');
        button.disabled = !ids.length;
        head.append(button);
      }
      list.append(head, ...rows);
    }
    list.classList.add('rlc-inbox-list');
    addGroup(t('Decisions', 'Décisions'), actions);
    addGroup(t('Updates', 'Infos'), updates);
    return view.innerHTML;
  };

  let readQueue = Promise.resolve();
  function markRead(ids) {
    if (!ids.length) return;
    const save = S.saveId;
    readQueue = readQueue.then(async () => {
      if (S?.saveId !== save) return;
      const response = await window.hub.setDayNote({ day:'rlc-inbox-read/v1', text:JSON.stringify(ids) });
      if (S?.saveId !== save || !response?.ok || !response.career) return;
      const requested = new Set(ids);
      const confirmed = new Set(response.career.inbox.filter(mail => requested.has(mail.id) && !mail.unread).map(mail => mail.id));
      for (const mail of currentMail()) {
        if (confirmed.has(mail.id)) mail.unread = false;
      }
      if (officeOpen && officeTab === 'inbox') render();
    }).catch(error => console.error('Career inbox could not mark messages read', error));
  }

  document.addEventListener('click', event => {
    if (!S?.career) return;
    const control = event.target.closest('[data-rlc-inbox-read],[data-action="office-open"],[data-action="office-tab"],[data-action="inbox-open"]');
    if (!control) return;
    const action = control.dataset.action;
    if ((action === 'office-open' && officeTab !== 'inbox') ||
        (action === 'office-tab' && control.dataset.otab !== 'inbox')) return;
    // The native inbox marks all unread mail on these clicks.
    event.preventDefault();
    event.stopImmediatePropagation();
    if (action === 'office-open') {
      officeOpen = true;
      windowJustOpened = true;
      render();
    } else if (action === 'office-tab') {
      officeTab = 'inbox';
      renderWindows();
    } else if (action === 'inbox-open') {
      const mail = currentMail().find(item => String(item.id) === control.dataset.mid);
      if (!mail) return;
      if (inboxOpenId === mail.id && control.dataset.link) {
        if (mail.unread) void markRead([mail.id]);
        void goToMailTarget(control.dataset.link);
        return;
      }
      inboxOpenId = mail.id;
      render();
      if (mail.unread) void markRead([mail.id]);
    } else {
      void markRead(informationIds());
    }
  }, true);

  const style = document.createElement('style');
  style.id = 'rlc-inbox-style';
  style.textContent = `
    .rlc-inbox-group { display:flex; flex-wrap:wrap; align-items:center; justify-content:space-between;
      gap:6px; padding:9px 10px; background:var(--panel-2); border-block-end:1px solid var(--rule); }
    .rlc-inbox-group h3 { margin:0; font-size:inherit; color:var(--head); }
    .rlc-inbox-deadline { margin-block-start:4px; color:var(--accent); font-size:.86em; }
    .rlc-inbox-list .ib-row-text { min-width:0; }
  `;
  document.head.append(style);
  if (typeof officeOpen !== 'undefined' && officeOpen && officeTab === 'inbox') render();
}

module.exports = { installCareerInbox, installCareerInboxUi };
