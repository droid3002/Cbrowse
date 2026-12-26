/* Cbrowse browser front end.
 * This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

"use strict";

var Cbrowse = {
  XUL_NS: "http://www.mozilla.org/keymaster/gatekeeper/there.is.only.xul",
  HOME: "cbrowse:start",
  VERSION: "0.1.0",

  tabs: [],
  activeIndex: -1,
  urlbarFocused: false,
  START_URI: "",
  _titleTimer: null,
  _hookedDocs: null,

  /* ---------------------------------------------------------- logging */

  log: function(msg) {
    try { dump("Cbrowse: " + msg + "\n"); } catch (e) {}
  },

  pref: function(name, fallback) {
    try {
      var p = Components.classes["@mozilla.org/preferences-service;1"]
                        .getService(Components.interfaces.nsIPrefBranch);
      return p.getCharPref(name);
    } catch (e) {
      return fallback;
    }
  },

  prefBool: function(name, fallback) {
    try {
      var p = Components.classes["@mozilla.org/preferences-service;1"]
                        .getService(Components.interfaces.nsIPrefBranch);
      return p.getBoolPref(name);
    } catch (e) {
      return fallback;
    }
  },

  /* ------------------------------------------------------ initialization */

  init: function(event) {
    try {
      this.log("initializing " + this.VERSION);
      this.tabsEl = document.getElementById("tabstrip");
      this.deck = document.getElementById("deck");
      this.deck.selectedIndex = -1;
      this.urlbar = document.getElementById("urlbar");
      this.urlbox = document.getElementById("urlbox");
      this.statusText = document.getElementById("status-text");
      this.progressEl = document.getElementById("progress");
      this.progressFill = document.getElementById("progress-fill");
      this.securityLabel = document.getElementById("security-label");
      this.backBtn = document.getElementById("back-btn");
      this.fwdBtn = document.getElementById("fwd-btn");
      this.reloadBtn = document.getElementById("reload-btn");
      this.goBtn = document.getElementById("go-btn");
      this._hookedDocs = new WeakMap();

      this.START_URI = this.buildStartPage();

      var urls = this.getCommandLineURLs();
      if (urls.length) {
        for (var i = 0; i < urls.length; i++) {
          this.createTab(urls[i], { select: i === 0 });
        }
        if (this.activeIndex < 0) this.selectTab(0);
      } else {
        this.createTab(null, { select: true });
      }

      this._titleTimer = window.setInterval(function() {
        try { Cbrowse.pollTitles(); } catch (e) {}
      }, 1000);

      this.log("ready with " + this.tabs.length + " tab(s)");
    } catch (e) {
      this.log("INIT ERROR: " + e + (e && e.stack ? "\n" + e.stack : ""));
      try { alert("Cbrowse failed to initialize:\n" + e); } catch (e2) {}
    }
  },

  shutdown: function() {
    if (this._titleTimer) {
      window.clearInterval(this._titleTimer);
      this._titleTimer = null;
    }
  },

  /* ------------------------------------------------------ start page */

  buildStartPage: function() {
    var html = [
      "<!DOCTYPE html>",
      "<html><head><meta charset=\"utf-8\"><title>New Tab</title>",
      "<style>",
      "*{box-sizing:border-box}",
      "html,body{margin:0;padding:0;height:100%;}",
      "body{background:#12131c;background-image:radial-gradient(ellipse at 50% 0%, #232a48 0%, #12131c 62%);",
      "color:#e9edf8;font-family:'Segoe UI','Liberation Sans','DejaVu Sans',Arial,sans-serif;",
      "display:-moz-box;display:flex;-moz-box-align:center;align-items:center;-moz-box-pack:center;justify-content:center;}",
      ".wrap{width:92%;max-width:640px;text-align:center;padding:24px 0 40px 0;}",
      ".logo{width:76px;height:76px;border-radius:22px;margin:0 auto 14px auto;",
      "background:#1a1b2c;border:2px solid #4cc2ff;color:#f4f7ff;font-size:42px;font-weight:700;",
      "line-height:72px;text-align:center;box-shadow:0 8px 30px rgba(0,0,0,.45);}",
      "h1{font-size:30px;font-weight:600;letter-spacing:.4px;margin:0 0 6px 0;color:#f4f7ff;}",
      ".tag{color:#8f9bb9;font-size:13.5px;margin:0 0 26px 0;}",
      "form.search{margin:0 0 22px 0;}",
      "input[type=search]{width:100%;height:48px;border-radius:12px;border:1px solid #343b5c;",
      "background:#181b2b;color:#eef2fc;font-size:16px;padding:0 18px;outline:none;",
      "font-family:inherit;box-shadow:0 4px 18px rgba(0,0,0,.25);}",
      "input[type=search]:focus{border-color:#4cc2ff;background:#141728;box-shadow:0 0 0 3px rgba(76,194,255,.16);}",
      ".links{display:-moz-box;display:flex;-moz-box-pack:center;justify-content:center;flex-wrap:wrap;gap:10px;margin:0 0 26px 0;}",
      ".links a{display:block;padding:9px 15px;border-radius:9px;background:#1a1d2e;border:1px solid #2a3050;",
      "color:#c7d2ea;text-decoration:none;font-size:13px;}",
      ".links a:hover{background:#242946;color:#fff;border-color:#3c456e;}",
      ".links a b{color:#4cc2ff;font-weight:600;margin-right:6px;}",
      ".foot{color:#5f6a85;font-size:11.5px;line-height:1.7;}",
      "a{color:#4cc2ff;}",
      "</style></head><body>",
      "<div class=\"wrap\">",
      "<div class=\"logo\">C</div>",
      "<h1>Cbrowse</h1>",
      "<p class=\"tag\">A focused, dark browser powered by the Gecko-derived Goanna engine</p>",
      "<form class=\"search\" action=\"https://duckduckgo.com/\" method=\"get\" accept-charset=\"utf-8\">",
      "<input type=\"search\" name=\"q\" placeholder=\"Search DuckDuckGo\" autocomplete=\"off\">",
      "</form>",
      "<div class=\"links\">",
      "<a href=\"https://duckduckgo.com/\"><b>D</b>DuckDuckGo</a>",
      "<a href=\"https://en.wikipedia.org/\"><b>W</b>Wikipedia</a>",
      "<a href=\"https://github.com/\"><b>G</b>GitHub</a>",
      "<a href=\"https://forum.palemoon.org/\"><b>P</b>Pale Moon Forum</a>",
      "<a href=\"https://www.mozilla.org/\"><b>M</b>Mozilla</a>",
      "<a href=\"https://example.com/\"><b>E</b>Example</a>",
      "</div>",
      "<p class=\"foot\">Cbrowse " + this.VERSION + " &middot; UXP XULRunner / Goanna 6.6.0.1 &middot; MPL 2.0</p>",
      "</div>",
      "</body></html>"
    ].join("");
    return "data:text/html;charset=utf-8," + encodeURIComponent(html);
  },

  /* ------------------------------------------------------ URL parsing */

  isStartURL: function(text) {
    if (!text) return true;
    var t = text.trim().toLowerCase();
    return t === this.HOME || t === "about:home" || t === "about:newtab" ||
           t === "cbrowse://start" || t === "cbrowse://newtab";
  },

  parseInput: function(text) {
    var t = (text || "").trim();
    if (!t) return this.HOME;
    if (this.isStartURL(t)) return this.HOME;

    // Explicit scheme (http:, https:, ftp:, file:, about:, data:, ...)
    if (/^(https?|ftp|file|about|data|view-source|chrome|resource|mailto):/i.test(t))
      return t;

    // Host name or IP address, optionally with port and path
    var hostish = /^[a-z0-9]([a-z0-9-]*[a-z0-9])?(\.[a-z0-9]([a-z0-9-]*[a-z0-9])?)*\.[a-z]{2,}(:\d+)?([\/?#].*)?$/i;
    var local = /^(localhost|\d{1,3}(\.\d{1,3}){3})(:\d+)?([\/?#].*)?$/i;
    if (local.test(t)) return "http://" + t;
    if (hostish.test(t) && !/\s/.test(t)) return "https://" + t;

    // Otherwise search
    var search = this.pref("cbrowse.searchURL", "https://duckduckgo.com/?q=%s");
    return search.replace("%s", encodeURIComponent(t));
  },

  /* ------------------------------------------------------ tabs */

  activeTab: function() {
    if (this.activeIndex < 0 || this.activeIndex >= this.tabs.length) return null;
    return this.tabs[this.activeIndex];
  },

  createTab: function(url, opts) {
    opts = opts || {};
    var select = opts.select !== false;
    var self = this;

    var index = this.tabs.length;
    var tab = {
      index: index,
      title: "New Tab",
      currentURL: "",
      displayURL: "",
      loading: false,
      progress: 0,
      statusMessage: "",
      securityState: 0,
      isStartPage: false,
      isErrorPage: false,
      errorURL: "",
      el: null,
      titleEl: null,
      panel: null,
      browser: null,
      listener: null
    };

    // Tab strip item
    var tabEl = document.createElementNS(this.XUL_NS, "hbox");
    tabEl.setAttribute("class", "tab");
    tabEl.setAttribute("align", "center");

    var titleEl = document.createElementNS(this.XUL_NS, "label");
    titleEl.setAttribute("class", "tab-title");
    titleEl.setAttribute("flex", "1");
    titleEl.setAttribute("crop", "end");
    titleEl.setAttribute("value", "New Tab");

    var closeEl = document.createElementNS(this.XUL_NS, "button");
    closeEl.setAttribute("class", "tab-close");
    closeEl.setAttribute("label", "×");
    closeEl.setAttribute("tooltiptext", "Close tab (Ctrl+W)");

    tabEl.appendChild(titleEl);
    tabEl.appendChild(closeEl);
    this.tabsEl.appendChild(tabEl);

    // Panel + browser
    var panel = document.createElementNS(this.XUL_NS, "vbox");
    panel.setAttribute("class", "tab-panel");
    panel.setAttribute("flex", "1");

    var browser = document.createElementNS(this.XUL_NS, "browser");
    browser.setAttribute("class", "cb-browser");
    browser.setAttribute("flex", "1");
    browser.setAttribute("autoscroll", "true");
    browser.setAttribute("disablehistory", "false");
    browser.setAttribute("messagemanagergroup", "browsers");
    panel.appendChild(browser);
    this.deck.appendChild(panel);

    tab.el = tabEl;
    tab.titleEl = titleEl;
    tab.panel = panel;
    tab.browser = browser;

    // Event listeners
    tabEl.addEventListener("click", function(e) {
      if (e.button !== 0) return;
      var idx = self.tabs.indexOf(tab);
      if (idx >= 0) self.selectTab(idx);
    }, false);

    closeEl.addEventListener("click", function(e) {
      e.stopPropagation();
      e.preventDefault();
      var idx = self.tabs.indexOf(tab);
      if (idx >= 0) self.closeTab(idx);
    }, false);

    browser.addEventListener("load", function(e) {
      try {
        if (e.target === browser.contentDocument)
          self.onPageLoad(tab);
      } catch (ex) { self.log("load handler error: " + ex); }
    }, true);

    // Progress listener
    tab.listener = this.makeProgressListener(tab);
    try {
      browser.addProgressListener(tab.listener,
        Components.interfaces.nsIWebProgress.NOTIFY_ALL);
    } catch (e) {
      this.log("addProgressListener failed: " + e);
    }

    this.tabs.push(tab);

    if (select) {
      this.selectTab(index);
      if (url) this.navigate(url, tab);
      else this.navigate(this.HOME, tab);
    } else if (url) {
      this.navigate(url, tab, true);
    }

    return tab;
  },

  newTab: function(url) {
    var tab = this.createTab(url || null, { select: true });
    if (!url) {
      // Put the cursor in the address bar for a fresh new tab
      this.focusURL();
    }
    return tab;
  },

  selectTab: function(index) {
    if (index < 0 || index >= this.tabs.length) return;
    this.activeIndex = index;
    this.deck.selectedIndex = index;

    for (var i = 0; i < this.tabs.length; i++) {
      var t = this.tabs[i];
      if (i === index) {
        t.el.setAttribute("class", "tab active");
        t.browser.setAttribute("type", "content-primary");
      } else {
        t.el.setAttribute("class", "tab");
        t.browser.removeAttribute("type");
      }
    }
    this.syncUIFromActive();
  },

  closeTab: function(index) {
    if (index < 0 || index >= this.tabs.length) return;
    var tab = this.tabs[index];
    var wasActive = (index === this.activeIndex);

    try { if (tab.loading) tab.browser.stop(); } catch (e) {}
    try {
      if (tab.listener)
        tab.browser.removeProgressListener(tab.listener);
    } catch (e) {}

    if (tab.el.parentNode) tab.el.parentNode.removeChild(tab.el);
    if (tab.panel.parentNode) tab.panel.parentNode.removeChild(tab.panel);

    this.tabs.splice(index, 1);

    if (this.tabs.length === 0) {
      window.close();
      return;
    }

    if (wasActive) {
      var next = Math.min(index, this.tabs.length - 1);
      this.activeIndex = -1;
      this.selectTab(next);
    } else if (index < this.activeIndex) {
      this.activeIndex--;
    }
  },

  closeActiveTab: function() {
    if (this.activeIndex >= 0) this.closeTab(this.activeIndex);
  },

  nextTab: function() {
    if (this.tabs.length < 2) return;
    this.selectTab((this.activeIndex + 1) % this.tabs.length);
  },

  prevTab: function() {
    if (this.tabs.length < 2) return;
    this.selectTab((this.activeIndex - 1 + this.tabs.length) % this.tabs.length);
  },

  openLinkInTab: function(url, foreground) {
    this.createTab(url, { select: !!foreground });
  },

  /* ------------------------------------------------------ navigation */

  navigate: function(url, tab, background) {
    tab = tab || this.activeTab();
    if (!tab) return;
    var target = url || this.HOME;
    if (target === this.HOME) target = this.HOME;

    tab.isErrorPage = false;
    tab.errorURL = "";
    if (this.isStartURL(target)) {
      tab.isStartPage = true;
      tab.currentURL = this.START_URI;
      try {
        tab.browser.loadURI(this.START_URI);
      } catch (e) {
        this.log("failed to load start page: " + e);
      }
    } else {
      tab.isStartPage = false;
      tab.currentURL = target;
      try {
        tab.browser.loadURI(target);
      } catch (e) {
        this.log("loadURI failed for " + target + ": " + e);
        this.loadErrorPage(tab, target, String(e));
      }
    }

    if (!background && tab === this.activeTab()) {
      this.updateAddressBar(true);
      this.updateNavButtons();
    }
  },

  loadErrorPage: function(tab, url, message) {
    var html = "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>Problem loading page</title>" +
      "<style>html,body{margin:0;height:100%;background:#12131c;color:#e7ecf7;" +
      "font-family:'Segoe UI','Liberation Sans','DejaVu Sans',Arial,sans-serif;}" +
      "body{display:-moz-box;display:flex;-moz-box-align:center;align-items:center;-moz-box-pack:center;justify-content:center;}" +
      ".box{max-width:560px;padding:32px;text-align:center}" +
      "h1{font-size:24px;font-weight:600;margin:0 0 12px 0}" +
      "p{color:#98a4c2;font-size:14px;line-height:1.6;margin:0 0 10px 0}" +
      ".u{color:#4cc2ff;word-break:break-all}" +
      ".m{font-family:monospace;font-size:12px;color:#7a86a6;background:#181b2b;border-radius:8px;padding:10px}" +
      "</style></head><body><div class=\"box\">" +
      "<h1>This page couldn't be loaded</h1>" +
      "<p class=\"u\">" + this.escapeHTML(url) + "</p>" +
      "<p>The address may be mistyped, or the site may be unavailable.</p>" +
      "<p class=\"m\">" + this.escapeHTML(message || "Unknown error") + "</p>" +
      "</div></body></html>";
    try {
      tab.isErrorPage = true;
      tab.isStartPage = false;
      tab.errorURL = url;
      tab.currentURL = url;
      var errorUri = "data:text/html;charset=utf-8," + encodeURIComponent(html);
      /* Replace the history entry so Back returns to the page the user came
         from rather than to this internal error document. */
      var flags = 0;
      try { flags = Components.interfaces.nsIWebNavigation.LOAD_FLAGS_REPLACE_HISTORY || 0; } catch (e1) {}
      if (flags && tab.browser.loadURIWithFlags)
        tab.browser.loadURIWithFlags(errorUri, flags);
      else
        tab.browser.loadURI(errorUri);
    } catch (e) { this.log("error page failed: " + e); }
  },

  escapeHTML: function(s) {
    return String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;")
                    .replace(/>/g, "&gt;").replace(/"/g, "&quot;");
  },

  reload: function() {
    var tab = this.activeTab();
    if (!tab) return;
    try {
      if (tab.isErrorPage && tab.errorURL) this.navigate(tab.errorURL, tab);
      else if (tab.isStartPage) tab.browser.loadURI(this.START_URI);
      else tab.browser.reload();
    } catch (e) { this.log("reload failed: " + e); }
  },

  reloadOrStop: function() {
    var tab = this.activeTab();
    if (!tab) return;
    if (tab.loading) {
      try { tab.browser.stop(); } catch (e) {}
    } else {
      this.reload();
    }
  },

  stop: function() {
    var tab = this.activeTab();
    if (tab && tab.loading) {
      try { tab.browser.stop(); } catch (e) {}
    }
  },

  goBack: function() {
    var tab = this.activeTab();
    if (!tab) return;
    try {
      if (tab.browser.webNavigation.canGoBack) tab.browser.goBack();
    } catch (e) {}
  },

  goForward: function() {
    var tab = this.activeTab();
    if (!tab) return;
    try {
      if (tab.browser.webNavigation.canGoForward) tab.browser.goForward();
    } catch (e) {}
  },

  goHome: function() {
    this.navigate(this.HOME);
  },

  /* ------------------------------------------------------ address bar */

  focusURL: function() {
    this.urlbar.focus();
    try { this.urlbar.select(); } catch (e) {}
  },

  focusContent: function() {
    var tab = this.activeTab();
    if (!tab) return;
    try { tab.browser.contentWindow.focus(); } catch (e) {}
  },

  onUrlbarFocus: function() {
    this.urlbarFocused = true;
    try { this.urlbox.setAttribute("class", "focused"); } catch (e) {}
  },

  onUrlbarBlur: function() {
    this.urlbarFocused = false;
    try { this.urlbox.removeAttribute("class"); } catch (e) {}
    this.updateAddressBar(true);
  },

  onUrlbarKeyPress: function(event) {
    var key = event.keyCode;
    if (key === 13) {
      event.preventDefault();
      event.stopPropagation();
      this.navigateFromUrlbar();
    } else if (key === 27) {
      event.preventDefault();
      event.stopPropagation();
      this.urlbar.blur();
      this.focusContent();
    }
  },

  navigateFromUrlbar: function() {
    var text = this.urlbar.value;
    var url = this.parseInput(text);
    var tab = this.activeTab();
    if (!tab) {
      tab = this.createTab(url, { select: true });
    } else {
      this.navigate(url, tab);
    }
    try { this.urlbar.blur(); } catch (e) {}
    this.focusContent();
  },

  updateAddressBar: function(force) {
    if (!this.urlbar) return;
    if (!force && this.urlbarFocused) return;
    var tab = this.activeTab();
    if (!tab) {
      this.urlbar.value = "";
      return;
    }
    var val = tab.isErrorPage ? (tab.errorURL || "") : (tab.currentURL || "");
    if (tab.isStartPage || val === this.START_URI) val = "";
    this.urlbar.value = val;
  },

  /* ------------------------------------------------------ progress listener */

  makeProgressListener: function(tab) {
    var self = this;
    var WPL = Components.interfaces.nsIWebProgressListener;
    return {
      QueryInterface: function(aIID) {
        if (aIID.equals(Components.interfaces.nsIWebProgressListener) ||
            aIID.equals(Components.interfaces.nsISupportsWeakReference) ||
            aIID.equals(Components.interfaces.nsISupports))
          return this;
        throw Components.results.NS_NOINTERFACE;
      },

      onStateChange: function(aWebProgress, aRequest, aStateFlags, aStatus) {
        if (!self.isTopLevel(tab, aWebProgress)) return;
        try {
          if (aStateFlags & WPL.STATE_IS_NETWORK) {
            if (aStateFlags & WPL.STATE_START) {
              tab.loading = true;
              tab.progress = 0;
              tab.statusMessage = "Loading…";
              if (tab === self.activeTab()) {
                self.updateLoadingUI();
                self.updateStatus();
              }
            } else if (aStateFlags & WPL.STATE_STOP) {
              tab.loading = false;
              tab.progress = 100;
              tab.statusMessage = "";
              if (tab === self.activeTab()) {
                self.updateLoadingUI();
                self.updateStatus();
                self.updateNavButtons();
                self.updateAddressBar(false);
              }
            }
          }
        } catch (e) { self.log("onStateChange error: " + e); }
      },

      onProgressChange: function(aWebProgress, aRequest, aCurSelf, aMaxSelf, aCurTotal, aMaxTotal) {
        if (!self.isTopLevel(tab, aWebProgress)) return;
        try {
          if (aMaxSelf > 0) tab.progress = Math.max(0, Math.min(100, Math.round(aCurSelf * 100 / aMaxSelf)));
          else if (aMaxTotal > 0) tab.progress = Math.max(0, Math.min(100, Math.round(aCurTotal * 100 / aMaxTotal)));
          if (tab === self.activeTab()) self.updateLoadingUI();
        } catch (e) {}
      },

      onLocationChange: function(aWebProgress, aRequest, aLocation, aFlags) {
        if (!self.isTopLevel(tab, aWebProgress)) return;
        try {
          var spec = aLocation ? aLocation.spec : "";
          if (!(tab.isErrorPage && /^data:text\/html/.test(spec))) {
            tab.isErrorPage = false;
            tab.errorURL = "";
            tab.currentURL = spec;
            tab.isStartPage = (spec === self.START_URI);
          }
          if (tab === self.activeTab()) {
            self.updateAddressBar(false);
            self.updateNavButtons();
            self.updateSecurityUI();
          }
        } catch (e) { self.log("onLocationChange error: " + e); }
      },

      onStatusChange: function(aWebProgress, aRequest, aStatus, aMessage) {
        if (!self.isTopLevel(tab, aWebProgress)) return;
        tab.statusMessage = aMessage || "";
        if (tab === self.activeTab() && !tab.loading) self.updateStatus();
      },

      onSecurityChange: function(aWebProgress, aRequest, aState) {
        if (!self.isTopLevel(tab, aWebProgress)) return;
        tab.securityState = aState || 0;
        if (tab === self.activeTab()) self.updateSecurityUI();
      },

      onRefreshAttempted: function() { return true; }
    };
  },

  isTopLevel: function(tab, aWebProgress) {
    try {
      if (!aWebProgress) return false;
      if (aWebProgress.DOMWindow === tab.browser.contentWindow) return true;
    } catch (e) {}
    try {
      // Fallback: some builds expose isTopLevel
      if (typeof aWebProgress.isTopLevel === "boolean") return aWebProgress.isTopLevel;
    } catch (e) {}
    return false;
  },

  /* ------------------------------------------------------ page lifecycle */

  onPageLoad: function(tab) {
    try {
      var doc = tab.browser.contentDocument;
      if (!doc) return;

      var uri = "";
      try { uri = tab.browser.currentURI.spec; } catch (e) { uri = tab.currentURL; }
      if (tab.isErrorPage && /^data:text\/html/.test(uri)) {
        /* Keep showing the failed address rather than the internal error
           document's data: URI. */
        uri = tab.errorURL || tab.currentURL;
      } else {
        tab.isErrorPage = false;
        tab.errorURL = "";
        tab.currentURL = uri;
        tab.isStartPage = (uri === this.START_URI);
      }
      tab.loading = false;
      tab.progress = 100;

      // Title
      var title = "";
      try { title = doc.title || ""; } catch (e) {}
      if (!title && tab.isStartPage) title = "New Tab";
      if (!title) {
        try { title = tab.browser.currentURI.host || uri; } catch (e) { title = uri; }
      }
      this.setTabTitle(tab, title || "New Tab");

      // Dark styling for Gecko's built-in error pages
      this.styleErrorPage(doc);

      // Intercept target=_blank / modified clicks inside the page
      this.attachLinkInterceptor(tab, doc);

      if (tab === this.activeTab()) {
        this.updateAddressBar(false);
        this.updateNavButtons();
        this.updateLoadingUI();
        this.updateStatus();
        this.updateSecurityUI();
      }
    } catch (e) {
      this.log("onPageLoad error: " + e);
    }
  },

  setTabTitle: function(tab, title) {
    title = String(title || "New Tab").replace(/\s+/g, " ").trim();
    if (!title) title = "New Tab";
    if (tab.title === title) return;
    tab.title = title;
    try { tab.titleEl.setAttribute("value", title); } catch (e) {}
    if (tab === this.activeTab()) {
      document.title = (title && title !== "New Tab") ? title + " — Cbrowse" : "Cbrowse";
    }
  },

  pollTitles: function() {
    for (var i = 0; i < this.tabs.length; i++) {
      var tab = this.tabs[i];
      try {
        if (tab.isStartPage) {
          this.setTabTitle(tab, "New Tab");
        } else {
          var doc = tab.browser.contentDocument;
          if (doc && doc.title) this.setTabTitle(tab, doc.title);
        }
      } catch (e) {}
    }
  },

  styleErrorPage: function(doc) {
    try {
      var uri = doc.documentURI || "";
      if (!/^about:(neterror|certerror|blocked|redirectloop|dnssec)/.test(uri)) return;
      if (doc.getElementById("cb-dark-style")) return;
      var style = doc.createElementNS("http://www.w3.org/1999/xhtml", "style");
      style.id = "cb-dark-style";
      style.textContent =
        "html, body { background-color: #12131c !important; color: #dde4f4 !important; }" +
        "body { font-family: 'Segoe UI', 'Liberation Sans', 'DejaVu Sans', Arial, sans-serif !important; }" +
        "a { color: #4cc2ff !important; }" +
        "#errorPageContainer { background-color: transparent !important; }" +
        "#errorTitleText, #errorShortDescText, #errorLongDesc, #errorLongContent { color: #dde4f4 !important; }" +
        ".errorShortDesc, .errorLongDesc { color: #aab5d1 !important; }" +
        "button, #errorTryAgain { background-color: #2a304d !important; color: #eef2fc !important;" +
        " border: 1px solid #3d466c !important; border-radius: 7px !important; padding: 6px 14px !important; }" +
        "button:hover, #errorTryAgain:hover { background-color: #363e63 !important; }";
      var head = doc.head || doc.getElementsByTagName("head")[0] || doc.documentElement;
      if (head) head.appendChild(style);
    } catch (e) {}
  },

  /* ------------------------------------------------------ link handling */

  attachLinkInterceptor: function(tab, doc) {
    try {
      if (!doc || !this._hookedDocs) return;
      if (this._hookedDocs.has(doc)) return;
      this._hookedDocs.set(doc, true);

      var self = this;
      doc.addEventListener("click", function(e) {
        try {
          if (e.defaultPrevented) return;
          var a = self.findAnchor(e.target);
          if (!a) return;
          var href = a.href;
          if (!href) return;
          var target = (a.getAttribute("target") || "").toLowerCase();
          var openNew = (target === "_blank") || (e.ctrlKey && e.button === 0) || (e.metaKey && e.button === 0);
          if (openNew) {
            e.preventDefault();
            e.stopPropagation();
            self.openLinkInTab(href, !(e.ctrlKey && e.shiftKey));
          }
        } catch (ex) {}
      }, true);

      doc.addEventListener("auxclick", function(e) {
        try {
          if (e.button !== 1) return;
          var a = self.findAnchor(e.target);
          if (!a || !a.href) return;
          e.preventDefault();
          e.stopPropagation();
          self.openLinkInTab(a.href, false);
        } catch (ex) {}
      }, true);
    } catch (e) {
      this.log("attachLinkInterceptor error: " + e);
    }
  },

  findAnchor: function(node) {
    try {
      while (node && node.nodeType === 1) {
        var name = (node.localName || node.nodeName || "").toLowerCase();
        if (name === "a" && node.getAttribute("href")) return node;
        node = node.parentNode;
      }
    } catch (e) {}
    return null;
  },

  /* ------------------------------------------------------ UI updates */

  updateLoadingUI: function() {
    var tab = this.activeTab();
    if (!tab) return;
    try {
      if (tab.loading) {
        this.reloadBtn.setAttribute("label", "✕");
        this.reloadBtn.setAttribute("tooltiptext", "Stop loading");
        this.progressEl.removeAttribute("hidden");
        var p = tab.progress || 0;
        if (p < 8) p = 8;
        this.progressFill.setAttribute("style", "width: " + p + "%");
      } else {
        this.reloadBtn.setAttribute("label", "↻");
        this.reloadBtn.setAttribute("tooltiptext", "Reload (Ctrl+R)");
        this.progressEl.setAttribute("hidden", "true");
        this.progressFill.setAttribute("style", "width: 0%");
      }
    } catch (e) {}
  },

  updateStatus: function() {
    var tab = this.activeTab();
    if (!tab) return;
    try {
      var text = "";
      if (tab.loading) text = "Loading…";
      else if (tab.statusMessage) text = tab.statusMessage;
      this.statusText.setAttribute("value", text);
    } catch (e) {}
  },

  updateNavButtons: function() {
    var tab = this.activeTab();
    if (!tab) return;
    try {
      var nav = tab.browser.webNavigation;
      if (nav && nav.canGoBack) this.backBtn.removeAttribute("disabled");
      else this.backBtn.setAttribute("disabled", "true");
      if (nav && nav.canGoForward) this.fwdBtn.removeAttribute("disabled");
      else this.fwdBtn.setAttribute("disabled", "true");
    } catch (e) {}
  },

  updateSecurityUI: function() {
    var tab = this.activeTab();
    if (!tab) return;
    try {
      var WPL = Components.interfaces.nsIWebProgressListener;
      var state = tab.securityState || 0;
      var isSecure = (WPL.STATE_IS_SECURE && (state & WPL.STATE_IS_SECURE));
      var isBroken = (WPL.STATE_IS_BROKEN && (state & WPL.STATE_IS_BROKEN));
      var mixedFlag = (WPL.STATE_LOADED_MIXED_ACTIVE_CONTENT || 0) | (WPL.STATE_LOADED_MIXED_DISPLAY_CONTENT || 0);
      var isMixed = (state & mixedFlag) !== 0;

      var cls = "security-label";
      var val = "";
      if (tab.isStartPage || tab.isErrorPage || !tab.currentURL) {
        val = "";
      } else if (isSecure && !isBroken && !isMixed) {
        val = "Secure";
        cls = "security-label secure";
      } else if (isBroken || isMixed) {
        val = "Mixed";
        cls = "security-label mixed";
      }
      this.securityLabel.setAttribute("class", cls);
      this.securityLabel.setAttribute("value", val);
      if (val) this.securityLabel.removeAttribute("hidden");
      else this.securityLabel.setAttribute("hidden", "true");
    } catch (e) {}
  },

  syncUIFromActive: function() {
    var tab = this.activeTab();
    if (!tab) return;
    this.updateAddressBar(true);
    this.updateNavButtons();
    this.updateLoadingUI();
    this.updateStatus();
    this.updateSecurityUI();
    try {
      document.title = (tab.title && tab.title !== "New Tab") ? tab.title + " — Cbrowse" : "Cbrowse";
    } catch (e) {}
    this.focusContent();
  },

  /* ------------------------------------------------------ command line */

  getCommandLineURLs: function() {
    var urls = [];
    try {
      /* The default command-line handler opens this window with the real
         nsICommandLine object as its first argument. Creating a fresh
         instance of the class gives an empty command line, so prefer the
         window argument. */
      var cl = null;
      try {
        if (window.arguments && window.arguments.length > 0 && window.arguments[0])
          cl = window.arguments[0];
      } catch (e0) {}
      if (!cl) {
        cl = Components.classes["@mozilla.org/toolkit/command-line;1"]
                       .createInstance(Components.interfaces.nsICommandLine);
      }
      var args = [];
      var len = cl.length;
      for (var i = 0; i < len; i++) {
        var arg = cl.getArgument(i);
        if (arg === "-app" || arg === "-profile" || arg === "-console" ||
            arg === "-UILocale" || arg === "-jsconsole" || arg === "--app" ||
            arg === "--profile" || arg === "-override" || arg === "-chrome" ||
            arg === "-file" || arg === "-d" || arg === "-osint" || arg === "-no-remote") {
          if (arg === "-app" || arg === "-profile" || arg === "-override" ||
              arg === "-chrome" || arg === "-file" || arg === "-UILocale") i++;
          continue;
        }
        if (arg.charAt(0) === "-") continue;
        args.push(arg);
      }
      for (var j = 0; j < args.length; j++) {
        var a = args[j];
        if (/^[a-z][a-z0-9+.-]*:/i.test(a)) urls.push(a);
        else urls.push(this.parseInput(a));
      }
    } catch (e) {
      this.log("command line parse error: " + e);
    }
    return urls;
  }
};
