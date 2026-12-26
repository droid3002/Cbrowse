/* Cbrowse default preferences
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

// Main chrome window
pref("toolkit.defaultChromeURI", "chrome://cbrowse/content/main.xul");
pref("toolkit.defaultChromeFeatures", "chrome,dialog=no,centerscreen,resizable=yes");
pref("general.useragent.extra.cbrowse", "Cbrowse/0.1.0");

// Cbrowse settings
pref("cbrowse.homepage", "cbrowse:start");
pref("cbrowse.searchURL", "https://duckduckgo.com/?q=%s");
pref("cbrowse.restoreSession", false);

// Link behaviour: open new windows as tabs where possible
pref("browser.link.open_newwindow", 3);
pref("browser.link.open_newwindow.restriction", 0);

// Keep the browser quiet and independent
pref("browser.shell.checkDefaultBrowser", false);
pref("browser.chrome.toolbar_tips", true);
pref("browser.dom.window.dump.enabled", true);
pref("browser.display.use_system_colors", false);
pref("browser.display.document_color_use", 0);
pref("browser.display.background_color", "#ffffff");
pref("browser.display.foreground_color", "#000000");
pref("browser.anchor_color", "#0b57d0");
pref("browser.visited_color", "#6b3fa0");
pref("browser.display.use_focus_colors", false);
pref("app.update.enabled", false);
pref("app.update.auto", false);
pref("extensions.update.enabled", false);
pref("extensions.getAddons.cache.enabled", false);
pref("toolkit.telemetry.enabled", false);
pref("datareporting.healthreport.uploadEnabled", false);
pref("datareporting.policy.dataSubmissionEnabled", false);
pref("dom.disable_window_move_resize", false);

// Always allow pages to use their own fonts; keep readable defaults
pref("font.default.x-western", "sans-serif");
pref("font.size.variable.x-western", 15);
pref("font.size.fixed.x-western", 13);
pref("network.dns.disableIPv6", true);
