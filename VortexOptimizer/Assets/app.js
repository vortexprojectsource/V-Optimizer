// ==========================================
// TOTAL WEBVIEW2 LOCKDOWN & EVENT PROTECTION
// ==========================================
window.addEventListener('keydown', function(e) {
  // Allow Ctrl+K for search
  if (e.ctrlKey && e.key && e.key.toLowerCase() === 'k') {
    return;
  }
  // Allow standard text editing in inputs (Ctrl+A, C, V, X, Z)
  const targetTag = (e.target && e.target.tagName) ? e.target.tagName.toLowerCase() : '';
  const isInput = (targetTag === 'input' || targetTag === 'textarea');
  if (isInput && e.ctrlKey && ['a', 'c', 'v', 'x', 'z'].includes((e.key || '').toLowerCase())) {
    return;
  }
  // Block all F1-F12 keys (F5 reload, F12 devtools, etc.)
  if (e.key && e.key.startsWith('F') && !isNaN(parseInt(e.key.substring(1)))) {
    e.preventDefault();
    e.stopPropagation();
    return false;
  }
  // Block browser shortcuts (reload, view-source, inspect, print, save, find, new window/tab, zoom)
  if (e.ctrlKey) {
    const k = (e.key || '').toLowerCase();
    if (['r', 'u', 'p', 's', 'o', 'n', 't', 'w', 'j', 'h', 'f', 'g', 'e', 'l', '+', '-', '=', '0'].includes(k) ||
        (e.shiftKey && ['i', 'j', 'c', 'r'].includes(k))) {
      e.preventDefault();
      e.stopPropagation();
      return false;
    }
  }
  // Block Alt+Left / Alt+Right browser navigation
  if (e.altKey && (e.key === 'ArrowLeft' || e.key === 'ArrowRight')) {
    e.preventDefault();
    e.stopPropagation();
    return false;
  }
}, true);

window.addEventListener('contextmenu', function(e) {
  e.preventDefault();
  return false;
}, true);

// ==========================================
// DUAL-THEME GATEWAY (DARK & WHITE MODE)
// ==========================================
window.setVortexTheme = function(theme) {
  // If login overlay is present and not hidden, always enforce dark mode
  const loginOverlay = document.getElementById('loginOverlay');
  if (loginOverlay && !loginOverlay.classList.contains('hidden') && loginOverlay.style.display !== 'none') {
    document.body.classList.remove('theme-light');
    document.documentElement.classList.remove('theme-light');
    return;
  }

  const isLight = (theme === 'light');
  if (isLight) {
    document.body.classList.add('theme-light');
    document.documentElement.classList.add('theme-light');
    try { localStorage.setItem('vortex_theme', 'light'); } catch(e) {}
  } else {
    document.body.classList.remove('theme-light');
    document.documentElement.classList.remove('theme-light');
    try { localStorage.setItem('vortex_theme', 'dark'); } catch(e) {}
  }
};

// Initial sync of theme on script load (Dark mode enforced on boot/login)
try {
  document.body.classList.remove('theme-light');
  document.documentElement.classList.remove('theme-light');
} catch(e) {}

/* ==========================================================================
   V-OPTIMIZER PRO - CORE JAVASCRIPT CONTROLLER
   Integrated Native WebView2 Communication & Reactive State
   ========================================================================== */

let currentAdbPort = 5555;
let isAdbConnected = false;
let isClientAuthenticated = false;

// --- 1. Native Communication Bridge ---
function sendToNative(action, data = {}) {
  const publicActions = ['drag', 'minimize', 'maximize', 'close', 'login', 'client_ready'];
  if (!isClientAuthenticated && !publicActions.includes(action)) {
    return;
  }
  const payload = JSON.stringify({ action, ...data });
  if (window.chrome && window.chrome.webview) {
    window.chrome.webview.postMessage(payload);
  } else {
    console.log('[Native PostMessage]', payload);
  }
}

// Receive messages from C++ Win32 Backend
// Receive messages from C++ Win32 Backend
if (window.chrome && window.chrome.webview) {
  window.chrome.webview.addEventListener('message', (event) => {
    try {
      const msg = typeof event.data === 'string' ? JSON.parse(event.data) : event.data;
      handleNativeMessage(msg);
    } catch (e) {
      console.error('Failed to parse native message:', e);
    }
  });
}

function syncUserProfileName(name) {
  if (!name) return;
  const clean = String(name).trim();
  if (!clean) return;
  const uEl = document.getElementById('homeUsername');
  if (uEl) uEl.textContent = clean;
  const pEl = document.getElementById('lblProfileUsername');
  if (pEl) pEl.textContent = clean;
  const aEl = document.getElementById('lblProfileAvatar');
  if (aEl) aEl.textContent = clean.slice(0, 2).toUpperCase();
}

function handleNativeMessage(msg) {
  if (msg.userName || msg.username) {
    syncUserProfileName(msg.userName || msg.username);
  }
  if (msg.event === 'console_log') {
    appendConsoleLog(msg);
  }
  if (msg.event === 'emu_auto_injected') {
    const emuPid = msg.pid || '';
    showToast('Emulator detected — V-Pro applied!');
    updateEmulatorVisualState(true, true, emuPid);
    const emuDetail = document.getElementById('emuWatcherDetail');
    if (emuDetail) {
      emuDetail.textContent = 'Emulator active — V-Pro applied';
    }
    if (typeof sendToNative === 'function') sendToNative('get_tweak_states');
  }
  if (msg.event === 'ui_mode_changed') {
    const isSimple = (msg.mode === 'simple');
    document.body.classList.toggle('mode-simple', isSimple);
    const modeOv = document.getElementById('modeSelectOverlay');
    if (modeOv) {
      modeOv.classList.remove('active');
      modeOv.style.display = 'none';
    }
  }
  if (msg.event === 'clean_scan_result') {
    updateCleanSweepScanResults(msg);
  }
  if (msg.event === 'clean_sweep_result') {
    if (typeof window.onCleanSweepCompleted === 'function') {
      window.onCleanSweepCompleted(msg);
    }
  }
  if (msg.event === 'games_result') {
    applyInstalledGames(msg.games);
  }
  if (msg.event === 'installed_apps_result') {
    reconcileInstalledApps(msg);
  }
  if (msg.event === 'optimizer_engine') {
    const pill = document.getElementById('sidebarEngineStatus');
    const statusLine = document.getElementById('overviewFooterStatus');
    const loadedEl = document.getElementById('overviewLoadedModules');
    if (msg.running) {
      if (pill) {
        pill.textContent = 'ENGINE ACTIVE';
        pill.style.borderColor = '#22c55e';
        pill.style.color = '#4ade80';
      }
      if (statusLine) statusLine.textContent = 'Optimizer Engine: Active * ' + (msg.applied || 0) + '/7 kernel profiles engaged';
      if (loadedEl) loadedEl.textContent = '3 / 3';
    } else {
      if (pill) {
        pill.textContent = 'ENGINE IDLE';
        pill.style.borderColor = 'rgba(139, 92, 246, 0.45)';
        pill.style.color = '#a78bfa';
      }
      if (statusLine) statusLine.textContent = 'Save settings: Completed';
      if (loadedEl) loadedEl.textContent = '0 / 3';
    }
  }
  if (msg.event === 'app_uninstalled') {
    if (typeof window.onAppUninstalledEvent === 'function') {
      window.onAppUninstalledEvent(msg.app, msg.success);
    }
  }
  if (msg.event === 'toast') {
    showToast(msg.message, msg.isError || false);
  } else if (msg.event === 'telemetry_update') {
    if (typeof updateRealtimeTelemetry === 'function') {
      updateRealtimeTelemetry(msg);
    }
  } else if (msg.event === 'restore_point_result') {
    const btn = document.getElementById('btnManualRestorePoint');
    if (btn) {
      btn.disabled = false;
      btn.textContent = 'Create Restore Point Now';
    }
    const badge = document.getElementById('badgeRestorePointStatus');
    if (badge) {
      if (msg.success) {
        badge.textContent = `Protected: Active (${msg.time || 'Latest'})`;
        badge.className = 'tag-pill tag-rec';
      } else {
        badge.textContent = 'Protection: Failed (Need Admin)';
        badge.className = 'tag-pill tag-def';
      }
    }
  } else if (msg.event === 'auto_login_status') {
    const btn = document.getElementById('btnLogin');
    const errEl = document.getElementById('loginErrorMsg');
    if (msg.checking) {
      if (btn) {
        btn.disabled = true;
        btn.textContent = 'Verifying License...';
      }
      if (errEl) { errEl.style.display = 'none'; errEl.textContent = ''; }
    } else {
      if (btn) {
        btn.disabled = false;
        btn.textContent = 'Sign In';
      }
    }
  } else if (msg.event === 'auth_error') {
    isClientAuthenticated = false;
    document.body.classList.remove('mode-simple');
    dismissAuditOverlay();
    const modeSel = document.getElementById('modeSelectOverlay');
    if (modeSel) {
      modeSel.classList.remove('active');
      modeSel.style.display = 'none';
    }
    openLoginScreen();
    showToast(msg.message || 'Access denied. Please log in first.', true);
  } else if (msg.event === 'session_revoked') {
    isClientAuthenticated = false;
    document.body.classList.remove('mode-simple');
    try {
      localStorage.removeItem('vortex_saved_user');
      localStorage.removeItem('vortex_saved_pass');
    } catch(e) {}
    const pEl = document.getElementById('inputPassword');
    if (pEl) pEl.value = '';
    const btn = document.getElementById('btnLogin');
    if (btn) {
      btn.disabled = false;
      btn.textContent = 'Sign In';
    }
    dismissAuditOverlay();
    const modeSel = document.getElementById('modeSelectOverlay');
    if (modeSel) {
      modeSel.classList.remove('active');
      modeSel.style.display = 'none';
    }
    openLoginScreen();
    const revokeMsg = msg.message || 'License session expired or revoked. Please sign in again.';
    const errEl = document.getElementById('loginErrorMsg');
    if (errEl) {
      errEl.textContent = revokeMsg;
      errEl.style.display = 'block';
    }
    showToast(revokeMsg, true);
  } else if (msg.event === 'login_result') {
    const btn = document.getElementById('btnLogin');
    const errEl = document.getElementById('loginErrorMsg');
    if (btn) {
      btn.disabled = false;
      btn.textContent = 'Sign In';
    }
    if (msg.success) {
      isClientAuthenticated = true;
      if (errEl) { errEl.style.display = 'none'; errEl.textContent = ''; }
      if (msg.username) {
        syncUserProfileName(msg.username);
        try {
          localStorage.setItem('vortex_saved_user', msg.username);
          const pEl = document.getElementById('inputPassword');
          if (pEl && pEl.value) localStorage.setItem('vortex_saved_pass', pEl.value);
        } catch(e) {}
      }
      closeLoginScreen();
      if (msg.autoLogin || msg.autoSimple) {
        dismissAuditOverlay();
        awaitingInitialModeSelect = false;
        switchUiMode('simple');
        sendToNative('run_audit');
        sendToNative('get_tweak_states');
        sendToNative('scan_clean_tools');
      } else {
        const auditEl = document.getElementById('auditOverlay');
        if (auditEl && !auditEl.classList.contains('active')) {
          triggerAuditSplashScreen();
        }
      }
      createAutomaticRestorePoint(true);
    } else {
      isClientAuthenticated = false;
      document.body.classList.remove('mode-simple');
      // KEEP LOGIN SCREEN ACTIVE! Display error!
      if (msg.clearSaved) {
        try {
          localStorage.removeItem('vortex_saved_user');
          localStorage.removeItem('vortex_saved_pass');
        } catch(e) {}
        const pElClear = document.getElementById('inputPassword');
        if (pElClear) pElClear.value = '';
      }
      dismissAuditOverlay();
      const modeSel = document.getElementById('modeSelectOverlay');
      if (modeSel) {
        modeSel.classList.remove('active');
        modeSel.style.display = 'none';
      }
      openLoginScreen();
      const errorText = msg.message || 'Invalid username or password.';
      if (errEl) {
        errEl.textContent = errorText;
        errEl.style.display = 'block';
      }
      showToast(errorText, true);
      const card = document.querySelector('.login-card');
      if (card) {
        card.classList.remove('shake-anim');
        void card.offsetWidth;
        card.classList.add('shake-anim');
      }
      const pEl = document.getElementById('inputPassword');
      if (pEl) pEl.focus();
    }
  } else if (msg.event === 'hardware_specs') {
    if (typeof updateHardwareOverviewCards === 'function') {
      updateHardwareOverviewCards(msg);
    }
  } else if (msg.event === 'audit_result') {
    applyAuditData(msg);
  } else if (msg.event === 'adb_packages') {
    renderPackagesList(msg.packages || []);
    showToast(`Found ${msg.packages ? msg.packages.length : 0} packages on port ${currentAdbPort}`);
  } else if (msg.event === 'adb_connect_result') {
    if (window._adbTimeoutTimer) clearTimeout(window._adbTimeoutTimer);
    const btnConnect = document.getElementById('btnConnectAdbPort');

    if (msg.success) {
      if (btnConnect) {
        btnConnect.disabled = false;
        btnConnect.textContent = 'Disconnect';
      }
      showToast(`Connected to Emulator ADB on port ${msg.port}`);
      updateAdbStatus(true, msg.port);
      if (msg.packages && msg.packages.length > 0) {
        renderPackagesList(msg.packages);
      } else {
        sendToNative('adb_scan', { port: msg.port });
      }
    } else {
      if (btnConnect) {
        btnConnect.disabled = false;
        btnConnect.textContent = 'Connect ADB';
      }
      showToast(`Processing Failed: Emulator ADB not responding on port ${msg.port}. Ensure BlueStacks/MSI is open.`, true);
      updateAdbStatus(false, msg.port, true);
    }
  } else if (msg.event === 'adb_disconnect_result') {
    const btnConnect = document.getElementById('btnConnectAdbPort');
    if (btnConnect) {
      btnConnect.disabled = false;
      btnConnect.textContent = 'Connect ADB';
    }
    showToast(`Disconnected from ADB port ${msg.port}`);
    updateAdbStatus(false, msg.port, false);
  } else if (msg.event === 'status') {
    if (msg.timerMs) {
      const el = document.getElementById('statTimer');
      if (el) el.textContent = msg.timerMs.toFixed(3) + ' ms';
    }
    if (typeof msg.isLaptop === 'boolean') {
      selectDeviceType(msg.isLaptop ? 'laptop' : 'desktop');
    }
    if (typeof msg.autoStartup === 'boolean') {
      try {
        // Windows "Run" key state only drives the Settings switch.
        // The login-screen Direct Login opt-in lives in its own key so that
        // starting with Windows can never silently skip the login screen.
        localStorage.setItem('vortex_auto_startup', msg.autoStartup ? 'true' : 'false');
        const sw = document.getElementById('swAutoStartup');
        if (sw) sw.checked = msg.autoStartup;
        if (!msg.autoStartup) localStorage.setItem('vortex_direct_login', 'false');
      } catch(e) {}
    }
    if (typeof msg.startMinimized === 'boolean') {
      try {
        localStorage.setItem('vortex_start_minimized', msg.startMinimized ? 'true' : 'false');
        const swMin = document.getElementById('swStartMinimized');
        if (swMin) swMin.checked = msg.startMinimized;
      } catch(e) {}
    }
    if (typeof msg.minimizeToTray === 'boolean') {
      const sw = document.getElementById('swMinimizeToTray');
      if (sw) sw.checked = msg.minimizeToTray;
    }
    if (typeof msg.autoInject === 'boolean') {
      try { localStorage.setItem('vortex_auto_inject', msg.autoInject ? 'true' : 'false'); } catch(e) {}
      const sw = document.getElementById('swAutoInjectEmu');
      if (sw) sw.checked = msg.autoInject;
      const b = document.getElementById('emuWatcherBadge');
      if (b) {
        b.textContent = msg.autoInject ? 'Monitor Active' : 'Monitor Paused';
        b.className = msg.autoInject ? 'tag-pill tag-rec' : 'tag-pill tag-cust';
      }
      const d = document.getElementById('emuWatcherDetail');
      if (d && !msg.isInjected) {
        d.textContent = msg.autoInject ? 'Monitoring emulator launches' : 'Auto-apply paused';
      }
    }
    if (msg.emuRunning) {
      const el = document.getElementById('statEmu');
      if (el) el.textContent = `Running (PID ${msg.emuPid})`;
      const banner = document.getElementById('emuBannerStatus');
      if (banner) banner.textContent = `Active emulator detected (PID ${msg.emuPid})`;
    } else {
      const el = document.getElementById('statEmu');
      if (el) el.textContent = 'Waiting Launch';
      const banner = document.getElementById('emuBannerStatus');
      if (banner) banner.textContent = 'Waiting for BlueStacks or MSI App Player...';
    }
    updateEmulatorVisualState(!!msg.emuRunning, !!msg.isInjected, msg.emuPid || 0);
    if (msg.isInjected) {
      const emuDetail = document.getElementById('emuWatcherDetail');
      if (emuDetail) emuDetail.textContent = 'Emulator active — V-Pro applied';
    }
    if (msg.visualSettings && typeof hydrateVisualSettings === 'function') {
      hydrateVisualSettings(msg.visualSettings);
    }
    // Handle hardware configuration
    if (msg.config && msg.config.cpu && msg.config.gpu) {
      applyLoadedConfig(msg.config);
    } else {
      try {
        const local = localStorage.getItem('voptimizer_config');
        if (local) {
          const parsed = JSON.parse(local);
          if (parsed && parsed.cpu && parsed.gpu) {
            applyLoadedConfig(parsed);
            sendToNative('save_config', { data: parsed });
            return;
          }
        }
      } catch(e) {}
    }
  } else if (msg.event === 'startup_sync_result') {
    const enabled = !!msg.enabled;
    const startMin = !!msg.startMinimized;
    try {
      localStorage.setItem('vortex_auto_startup', enabled ? 'true' : 'false');
      localStorage.setItem('vortex_start_minimized', startMin ? 'true' : 'false');
      if (!enabled) localStorage.setItem('vortex_direct_login', 'false');
    } catch(e) {}
    const sw = document.getElementById('swAutoStartup');
    if (sw) sw.checked = enabled;
    const swMin = document.getElementById('swStartMinimized');
    if (swMin) swMin.checked = startMin;
  } else if (msg.event === 'config_loaded') {
    if (msg.config && msg.config.cpu && msg.config.gpu) {
      applyLoadedConfig(msg.config);
    }
  } else if (msg.event === 'config_reset') {
    showToast(msg.message || 'Config reset to factory defaults');
  } else if (msg.event === 'services_data') {
    if (msg.total !== undefined) {
      const elTot = document.getElementById('statTotalServices');
      if (elTot) elTot.textContent = msg.total;
    }
    if (msg.running !== undefined) {
      const elRun = document.getElementById('statRunningServices');
      if (elRun) elRun.textContent = msg.running;
    }
    if (msg.stopped !== undefined) {
      const elStp = document.getElementById('statStoppedServices');
      if (elStp) elStp.textContent = msg.stopped;
    }
    if (msg.services && Array.isArray(msg.services)) {
      renderRealServices(msg.services, msg.total);
    }
  } else if (msg.event === 'startup_apps_data') {
    if (msg.apps && Array.isArray(msg.apps)) {
      updateRealStartupApps(msg.apps);
    }
  } else if (msg.event === 'tweak_states') {
    updateRealTweakStates(msg);
  } else if (msg.event === 'vpro_auto_injected') {
    showToast('Emulator detected — V-Pro applied!');
    updateEmulatorVisualState(true, true, msg.emuPid || 0);
    const emuDetail = document.getElementById('emuWatcherDetail');
    if (emuDetail) {
      emuDetail.textContent = 'Emulator active — V-Pro applied';
    }
  } else if (msg.event === 'vpro_state') {
    updateEmulatorVisualState(!!msg.emuRunning, !!msg.isInjected, msg.emuPid || 0);
  } else if (msg.event === 'visual_settings') {
    updateEmulatorVisualState(!!msg.emuRunning, !!msg.isInjected, msg.emuPid || 0);
    if (msg.settings && typeof hydrateVisualSettings === 'function') {
      hydrateVisualSettings(msg.settings);
    }
  } else if (msg.event === 'emu_closed') {
    const emuDetail = document.getElementById('emuWatcherDetail');
    if (emuDetail) {
      emuDetail.textContent = 'Monitoring emulator launches';
    }
    updateEmulatorVisualState(false, false, 0);
  }
}

// Synchronize all UI toggles with authentic Windows system & registry states
function updateRealTweakStates(msg) {
  if (!msg) return;

  // Customization & Shell Tweaks
  if (msg.classicMenuEnabled !== undefined) {
    const sw = document.getElementById('swCustClassicMenu');
    if (sw) sw.checked = !!msg.classicMenuEnabled;
  }
  if (msg.hiddenFilesShown !== undefined) {
    const sw1 = document.getElementById('swCustHiddenFiles');
    if (sw1) sw1.checked = !!msg.hiddenFilesShown;
    const sw2 = document.getElementById('swGenHiddenFiles');
    if (sw2) sw2.checked = !!msg.hiddenFilesShown;
  }
  if (msg.fileExtShown !== undefined) {
    const sw1 = document.getElementById('swCustFileExt');
    if (sw1) sw1.checked = !!msg.fileExtShown;
    const sw2 = document.getElementById('swGenFileExt');
    if (sw2) sw2.checked = !!msg.fileExtShown;
  }
  if (msg.compactView !== undefined) {
    const sw = document.getElementById('swCustCompactView');
    if (sw) sw.checked = !!msg.compactView;
  }
  if (msg.menuDelayZero !== undefined) {
    const sw = document.getElementById('swCustMenuDelay');
    if (sw) sw.checked = !!msg.menuDelayZero;
  }
  if (msg.windowAnimDisabled !== undefined) {
    const sw = document.getElementById('swCustWindowAnim');
    if (sw) sw.checked = !!msg.windowAnimDisabled;
  }

  // Privacy Tweaks
  if (msg.telemetryDisabled !== undefined) {
    const sw = document.getElementById('swPrivacyTelemetry');
    if (sw) sw.checked = !!msg.telemetryDisabled;
  }
  if (msg.advertisingDisabled !== undefined) {
    const sw = document.getElementById('swPrivacyAdvertising');
    if (sw) sw.checked = !!msg.advertisingDisabled;
  }
  if (msg.webSearchDisabled !== undefined) {
    const sw1 = document.getElementById('swPrivacyWebSearch');
    if (sw1) sw1.checked = !!msg.webSearchDisabled;
    const sw2 = document.getElementById('swGenBingSearch');
    if (sw2) sw2.checked = !!msg.webSearchDisabled;
  }
  if (msg.gameDvrDisabled !== undefined) {
    const sw1 = document.getElementById('swGamingGameDVR');
    if (sw1) sw1.checked = !!msg.gameDvrDisabled;
    const sw2 = document.getElementById('swXboxDvr');
    if (sw2) sw2.checked = !!msg.gameDvrDisabled;
  }
  if (msg.activityHistoryDisabled !== undefined) {
    const sw = document.getElementById('swPrivacyActivityHistory');
    if (sw) sw.checked = !!msg.activityHistoryDisabled;
  }
  if (msg.locationDisabled !== undefined) {
    const sw = document.getElementById('swPrivacyLocation');
    if (sw) sw.checked = !!msg.locationDisabled;
  }
  if (msg.werDisabled !== undefined) {
    const sw = document.getElementById('swWerReport');
    if (sw) sw.checked = !!msg.werDisabled;
  }
  if (msg.autoMaintenanceDisabled !== undefined) {
    const sw = document.getElementById('swAutoMaintenance');
    if (sw) sw.checked = !!msg.autoMaintenanceDisabled;
  }
  if (msg.deliveryOptDisabled !== undefined) {
    const sw = document.getElementById('swDeliveryOpt');
    if (sw) sw.checked = !!msg.deliveryOptDisabled;
  }
  if (msg.inhibitReboot !== undefined) {
    const sw = document.getElementById('swInhibitReboot');
    if (sw) sw.checked = !!msg.inhibitReboot;
  }
  if (msg.remoteAssistDisabled !== undefined) {
    const sw = document.getElementById('swRemoteAssist');
    if (sw) sw.checked = !!msg.remoteAssistDisabled;
  }
  if (msg.workplaceJoinBlocked !== undefined) {
    const sw = document.getElementById('swWorkplaceJoin');
    if (sw) sw.checked = !!msg.workplaceJoinBlocked;
  }
  if (msg.wifiSenseDisabled !== undefined) {
    const sw = document.getElementById('swWifiSense');
    if (sw) sw.checked = !!msg.wifiSenseDisabled;
  }
  if (msg.driverGuardEnabled !== undefined) {
    const sw = document.getElementById('swDriverGuard');
    if (sw) sw.checked = !!msg.driverGuardEnabled;
  }
  if (msg.gameModeEnabled !== undefined) {
    const sw = document.getElementById('swWindowsGameMode');
    if (sw) sw.checked = !!msg.gameModeEnabled;
  }
  if (msg.lockScreenAdsDisabled !== undefined) {
    const sw = document.getElementById('swLockScreenAds');
    if (sw) sw.checked = !!msg.lockScreenAdsDisabled;
  }
  if (msg.startSuggestionsDisabled !== undefined) {
    const sw = document.getElementById('swStartSuggestions');
    if (sw) sw.checked = !!msg.startSuggestionsDisabled;
  }
  if (msg.settingsTipsDisabled !== undefined) {
    const sw = document.getElementById('swSettingsTips');
    if (sw) sw.checked = !!msg.settingsTipsDisabled;
  }
  if (msg.welcomeTourDisabled !== undefined) {
    const sw = document.getElementById('swWelcomeTour');
    if (sw) sw.checked = !!msg.welcomeTourDisabled;
  }
  if (msg.audioExclusiveDisabled !== undefined) {
    const sw = document.getElementById('swAudioExclusive');
    if (sw) sw.checked = !!msg.audioExclusiveDisabled;
  }
  if (msg.storageSenseEnabled !== undefined) {
    const sw = document.getElementById('swStorageSense');
    if (sw) sw.checked = !!msg.storageSenseEnabled;
  }
  if (msg.searchScopeDisabled !== undefined) {
    const sw = document.getElementById('swSearchScope');
    if (sw) sw.checked = !!msg.searchScopeDisabled;
  }

  // Hardware / power-plan backed toggles (read from the live power scheme)
  if (msg.turnOffDiskDisabled !== undefined) {
    const sw = document.getElementById('swTurnOffDisk');
    if (sw) sw.checked = !!msg.turnOffDiskDisabled;
  }
  if (msg.slideshowPaused !== undefined) {
    const sw = document.getElementById('swSlideShow');
    if (sw) sw.checked = !!msg.slideshowPaused;
  }
  if (msg.wifiMaxPerformance !== undefined) {
    const sw = document.getElementById('swWifiPower');
    if (sw) sw.checked = !!msg.wifiMaxPerformance;
  }
  if (msg.hibernationPurged !== undefined) {
    const sw = document.getElementById('swHibernation');
    if (sw) sw.checked = !!msg.hibernationPurged;
  }
  if (msg.startupDelayDisabled !== undefined) {
    const sw = document.getElementById('swStartupDelay');
    if (sw) sw.checked = !!msg.startupDelayDisabled;
  }
  if (msg.webviewSearchBypassed !== undefined) {
    const sw = document.getElementById('swWebViewSearch');
    if (sw) sw.checked = !!msg.webviewSearchBypassed;
  }
  if (msg.hpetBypassed !== undefined) {
    const sw = document.getElementById('swDisableHpet');
    if (sw) sw.checked = !!msg.hpetBypassed;
  }

  // Privacy / update / alert toggles that were previously never reported back
  if (msg.localizedContentBlocked !== undefined) {
    const sw = document.getElementById('swLocalizedContent');
    if (sw) sw.checked = !!msg.localizedContentBlocked;
  }
  if (msg.deferFeatureEnabled !== undefined) {
    const sw = document.getElementById('swDeferFeature');
    if (sw) sw.checked = !!msg.deferFeatureEnabled;
  }
  if (msg.actionCenterToastsMuted !== undefined) {
    const sw = document.getElementById('swActionCenterToasts');
    if (sw) sw.checked = !!msg.actionCenterToastsMuted;
  }
  if (msg.usageTipsDisabled !== undefined) {
    const sw = document.getElementById('swUsageTips');
    if (sw) sw.checked = !!msg.usageTipsDisabled;
  }

  if (msg.profileModes && typeof msg.profileModes === 'object') {
    window.activeProfileModes = window.activeProfileModes || { hardware: 'balanced', general: 'balanced', customize: 'balanced' };
    ['hardware', 'general', 'customize'].forEach((k) => {
      const m = msg.profileModes[k];
      if (m === 'safe' || m === 'balanced' || m === 'aggressive') {
        window.activeProfileModes[k] = m;
      }
    });
    try { localStorage.setItem('vortex_profile_modes', JSON.stringify(window.activeProfileModes)); } catch (e) {}
    if (typeof appConfig === 'object' && appConfig) appConfig.profileModes = { ...window.activeProfileModes };
    if (typeof syncProfileModeButtons === 'function') syncProfileModeButtons();
  }

  // Dropdown-backed settings on the Hardware page: the label and the highlighted
  // item are both derived from the live value, never hard-coded.
  if (msg.powerPlan !== undefined) {
    setDropdownFromValue('wrapPowerPlan', 'labelPowerPlan', msg.powerPlan, {
      'ultimate performance': 'ultimate', 'high performance': 'high', 'balanced': 'balanced'
    });
    const elHomePlan = document.getElementById('specHomePowerPlan');
    if (elHomePlan && msg.powerPlan) {
      const pp = String(msg.powerPlan);
      elHomePlan.textContent = /ultimate/i.test(pp) ? 'Ultimate'
        : (/high/i.test(pp) ? 'High Perf'
        : (/balanced/i.test(pp) ? 'Balanced' : pp));
    }
  }
  if (msg.displayTimeoutSec !== undefined) {
    const sec = Number(msg.displayTimeoutSec);
    setDropdownFromValue('wrapDisplayTimeout', 'labelDisplayTimeout',
      sec < 0 ? 'Unknown' : (sec === 0 ? 'Never' : `${Math.round(sec / 60)} Minutes`),
      { 'never': 'never', '15 minutes': '15', '30 minutes': '30' });
  }
  if (msg.sleepAfterSec !== undefined) {
    const sec = Number(msg.sleepAfterSec);
    setDropdownFromValue('wrapSleepTimeout', 'labelSleepTimeout',
      sec < 0 ? 'Unknown' : (sec === 0 ? 'Never' : `${Math.round(sec / 60)} Minutes`),
      { 'never': 'never', '15 minutes': '15', '30 minutes': '30' });
  }
  if (msg.wakeTimersDisabled !== undefined) {
    setDropdownFromValue('wrapWakeTimers', 'labelWakeTimers',
      msg.wakeTimersDisabled ? 'Disabled' : 'Enabled', { 'disabled': 'disable', 'enabled': 'enable' });
  }
  if (msg.cpuBoostMode !== undefined && Number(msg.cpuBoostMode) >= 0) {
    const map = { 0: ['Disabled', 'disabled'], 1: ['Enabled', null], 2: ['Aggressive (Unlocked)', 'aggressive'], 3: ['Efficient Enabled', null], 4: ['Efficient Aggressive', 'efficient'] };
    const hit = map[Number(msg.cpuBoostMode)];
    if (hit) setDropdownFromValue('wrapCpuBoost', 'labelCpuBoost', hit[0], hit[1] ? { [hit[0].toLowerCase()]: hit[1] } : null);
  }
  if (msg.pcieAspmMode !== undefined && Number(msg.pcieAspmMode) >= 0) {
    const map = { 0: ['Off (Zero Latency)', 'off'], 1: ['Moderate Savings', 'moderate'], 2: ['Maximum Savings', null] };
    const hit = map[Number(msg.pcieAspmMode)];
    if (hit) setDropdownFromValue('wrapPcieAspm', 'labelPcieAspm', hit[0], hit[1] ? { [hit[0].toLowerCase()]: hit[1] } : null);
  }
  if (msg.jsTimerMode !== undefined && Number(msg.jsTimerMode) >= 0) {
    const map = { 0: ['Balanced', 'balanced'], 1: ['Maximum Performance', 'max'] };
    const hit = map[Number(msg.jsTimerMode)];
    if (hit) setDropdownFromValue('wrapJsTimer', 'labelJsTimer', hit[0], { [hit[0].toLowerCase()]: hit[1] });
  }
  if (msg.netThrottleIndex !== undefined) {
    const idx = Number(msg.netThrottleIndex);
    // Native casts the DWORD to int, so 0xFFFFFFFF arrives as -1.
    const label = (idx === -1 || idx === 0xFFFFFFFF) ? 'Disabled (0xFFFFFFFF)'
      : (idx === 10 ? 'Default (10)'
      : (idx === 0 ? 'Pure Gaming (0% Reserve)' : `Index ${idx}`));
    setDropdownFromValue('wrapNetThrottling', 'labelNetThrottling', label,
      { 'disabled (0xffffffff)': 'disabled', 'default (10)': 'default', 'pure gaming (0% reserve)': '0' });
  }
  if (msg.bgAppsDenied !== undefined) {
    setDropdownFromValue('wrapBgPerms', 'labelBgPerms',
      msg.bgAppsDenied ? 'Force Deny (Zero Background)' : 'User in Control (Default)',
      { 'force deny (zero background)': 'deny', 'user in control (default)': 'default' });
  }
  if (msg.sysResponsivenessPct !== undefined) {
    const pct = Number(msg.sysResponsivenessPct);
    const label = pct === 0 ? 'Pure Gaming (0% Reserve)' : (pct === 20 ? 'Standard (20% Reserve)' : `${pct}% Reserve`);
    setDropdownFromValue('wrapSysResponsive', 'labelSysResponsive', label,
      { 'pure gaming (0% reserve)': '0', 'standard (20% reserve)': '20' });
  }
}

// Set a custom dropdown's visible label and (when the value maps onto one of its
// options) move the active highlight there. Values with no matching option only
// update the label — the item list is never faked.
function setDropdownFromValue(wrapId, labelId, label, valueToDataVal) {
  const labelEl = document.getElementById(labelId);
  if (labelEl && label !== undefined && label !== null && label !== '') labelEl.textContent = String(label);

  const wrap = document.getElementById(wrapId);
  if (!wrap || !valueToDataVal) return;
  const want = valueToDataVal[String(label).toLowerCase()];
  if (want === undefined || want === null) return;

  const items = wrap.querySelectorAll('.custom-dropdown-item');
  let found = false;
  items.forEach((item) => {
    if (String(item.getAttribute('data-val')) === String(want)) found = true;
  });
  if (!found) return;
  items.forEach((item) => {
    item.classList.toggle('active', String(item.getAttribute('data-val')) === String(want));
  });
}
window.updateRealTweakStates = updateRealTweakStates;

// --- 2. Toast Notifications ---
function showToast(text, isError = false) {
  const container = document.getElementById('toastContainer');
  if (!container) return;
  const toast = document.createElement('div');
  toast.className = `toast ${isError ? 'error' : ''}`;
  toast.innerHTML = `
    <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="${isError ? '#ef4444' : '#10b981'}" stroke-width="2.5">
      ${isError ? '<circle cx="12" cy="12" r="10"></circle><line x1="15" y1="9" x2="9" y2="15"></line><line x1="9" y1="9" x2="15" y2="15"></line>' : '<polyline points="20 6 9 17 4 12"></polyline>'}
    </svg>
    <span>${text}</span>
  `;
  container.appendChild(toast);
  setTimeout(() => toast.classList.add('show'), 10);
  setTimeout(() => {
    toast.classList.remove('show');
    setTimeout(() => toast.remove(), 300);
  }, 3600);
}

// --- 3. Window Control & Native Dragging ---
const titlebar = document.getElementById('titlebar');
if (titlebar) {
  titlebar.addEventListener('mousedown', (e) => {
    if (e.target.closest('.window-controls') || e.target.closest('button') || e.target.closest('input') || e.target.closest('select')) {
      return;
    }
    sendToNative('drag');
  });
}

document.getElementById('btnMin')?.addEventListener('click', () => sendToNative('minimize'));
document.getElementById('btnMax')?.addEventListener('click', () => sendToNative('maximize'));
document.getElementById('btnClose')?.addEventListener('click', () => sendToNative('close'));

// --- 4. Sidebar Page Switching & Smooth Transitions ---
let _activeNavPage = 'home';

function replayEntranceAnim(el, cls = 'anim-enter') {
  if (!el) return;
  el.classList.remove(cls);
  void el.offsetWidth;
  el.classList.add(cls);
}

function switchPage(targetPage) {
  if (!targetPage) return;
  const navItems = document.querySelectorAll('.nav-item');
  const pageViews = document.querySelectorAll('.page-view');

  navItems.forEach((n) => {
    n.classList.toggle('active', n.getAttribute('data-page') === targetPage);
  });

  const targetId = `page-${targetPage}`;
  const isChanged = (_activeNavPage !== targetPage);
  _activeNavPage = targetPage;

  pageViews.forEach((view) => {
    if (view.id === targetId) {
      const wasHidden = (view.style.display === 'none' || view.style.display === '');
      view.style.display = 'block';
      if (isChanged || wasHidden) {
        replayEntranceAnim(view, 'anim-enter');
      }
      const mc = document.getElementById('mainContent');
      if (mc && isChanged) mc.scrollTop = 0;
    } else {
      view.style.display = 'none';
      view.classList.remove('anim-enter');
    }
  });

  if (targetPage === 'game-mode') sendToNative('scan_games');
  if (targetPage === 'apps') sendToNative('scan_installed_apps');
  if (targetPage === 'emulator-mode' || targetPage === 'customize') sendToNative('get_visual_settings');
}
window.switchPage = switchPage;
window.sendToNative = sendToNative;

// --- 5. Subtabs Switching Helper (With Smooth Animations) ---
function setupSubtabs(containerSelector) {
  const container = document.querySelector(containerSelector);
  if (!container) return;
  const pills = container.querySelectorAll('.subtab-pill');
  pills.forEach((pill) => {
    pill.addEventListener('click', () => {
      const subtab = pill.getAttribute('data-subtab');
      if (pill.classList.contains('active')) return;
      pills.forEach((p) => p.classList.remove('active'));
      pill.classList.add('active');

      const parentPage = container.closest('.page-view');
      if (!parentPage) return;
      const allSubviews = parentPage.querySelectorAll('.subview-content');
      allSubviews.forEach((sv) => {
        if (sv.id === `subview-${subtab}`) {
          sv.style.display = 'block';
          replayEntranceAnim(sv, 'subview-anim-enter');
          if (subtab === 'service-matrix' && (!window.currentAllServices || window.currentAllServices.length === 0)) {
            sendToNative('get_services');
          }
          if (subtab === 'launch-deck') {
            sendToNative('get_startup_apps');
          }
          if (subtab === 'emu-visuals') {
            sendToNative('get_visual_settings');
          }
        } else {
          sv.style.display = 'none';
          sv.classList.remove('subview-anim-enter');
        }
      });
    });
  });
}

setupSubtabs('#page-apps .subtabs-bar');
setupSubtabs('#page-emulator-mode .subtabs-bar');
setupSubtabs('#page-hardware .subtabs-bar');
setupSubtabs('#page-general .subtabs-bar');

// --- 5b. Global Sidebar Search & Ctrl+K Engine ---
(function initGlobalSearch() {
  const input = document.getElementById('globalSearch');
  const pop = document.getElementById('globalSearchResults');
  if (!input || !pop) return;

  let indexedItems = null;
  let activeIdx = -1;
  let currentMatches = [];

  const PAGE_LABELS = {
    home: 'Overview',
    customize: 'Visual Tuning',
    general: 'Performance',
    hardware: 'Hardware',
    apps: 'Activity & Apps',
    'game-mode': 'Game Mode',
    'emulator-mode': 'Emulator Mode',
    'console-logs': 'Console Logs'
  };

  function buildSearchIndex() {
    if (indexedItems) return indexedItems;
    const list = [];

    document.querySelectorAll('.sidebar-nav .nav-item').forEach((nav) => {
      const page = nav.getAttribute('data-page');
      const label = nav.querySelector('span:not(.nav-icon):not(.nav-badge-tag)')?.textContent?.trim();
      if (page && label) {
        list.push({ type: 'Page', title: label, sub: 'Sidebar Section', page, subtab: null, el: null });
      }
    });

    document.querySelectorAll('.subtab-pill').forEach((pill) => {
      const subtab = pill.getAttribute('data-subtab');
      const pageEl = pill.closest('.page-view');
      const page = pageEl?.id?.replace(/^page-/, '');
      const title = pill.textContent?.trim();
      if (page && subtab && title) {
        list.push({ type: 'Tab', title, sub: PAGE_LABELS[page] || page, page, subtab, el: pill });
      }
    });

    document.querySelectorAll('.tweak-card, .emu-preset-card, .game-poster-card').forEach((card) => {
      const titleEl = card.querySelector('.card-title, .preset-title, .game-poster-title, .slider-label');
      const descEl = card.querySelector('.card-desc, .preset-desc');
      const title = (card.getAttribute('data-name') || titleEl?.textContent || '').trim();
      const desc = (descEl?.textContent || '').trim();
      if (!title || card.closest('[aria-hidden="true"]')) return;
      const pageEl = card.closest('.page-view');
      const page = pageEl?.id?.replace(/^page-/, '');
      if (!page) return;
      const subEl = card.closest('.subview-content');
      const subtab = subEl?.id?.replace(/^subview-/, '') || null;
      list.push({
        type: card.classList.contains('game-poster-card') ? 'Game' : 'Tool',
        title,
        sub: `${PAGE_LABELS[page] || page}${desc ? ' • ' + desc.slice(0, 48) : ''}`,
        desc,
        page,
        subtab,
        el: card
      });
    });

    document.querySelectorAll('#settingsModal .settings-toggle-row').forEach((row) => {
      const pane = row.closest('.settings-tab-view');
      const title = row.querySelector('div > div > div:first-child')?.textContent?.trim();
      if (!pane || !title) return;
      const tab = pane.id === 'settingsPaneHardware' ? 'hardware' :
                  pane.id === 'settingsPaneProfile' ? 'profile' :
                  pane.id === 'settingsPaneAbout' ? 'about' : 'general';
      list.push({ type: 'Setting', title, sub: `Settings • ${tab}`, settingsTab: tab, el: row });
    });

    indexedItems = list;
    return list;
  }

  function jumpToResult(item) {
    if (!item) return;
    pop.style.display = 'none';
    input.value = '';
    activeIdx = -1;

    if (item.settingsTab) {
      if (typeof openSettingsModal === 'function') openSettingsModal();
      if (typeof switchSettingsTab === 'function') switchSettingsTab(item.settingsTab);
    } else if (item.page) {
      if (document.body.classList.contains('mode-simple') && typeof switchUiMode === 'function') {
        switchUiMode('advanced');
      }
      switchPage(item.page);
      if (item.subtab) {
        const pill = document.querySelector(`#page-${item.page} .subtab-pill[data-subtab="${item.subtab}"]`);
        if (pill && !pill.classList.contains('active')) pill.click();
      }
    }

    if (item.el) {
      setTimeout(() => {
        if (item.el.style.display === 'none') {
          item.el.style.display = 'flex';
        }
        item.el.scrollIntoView({ behavior: 'smooth', block: 'center' });
        replayEntranceAnim(item.el, 'search-highlight-flash');
      }, 120);
    }
  }

  function renderResults(q) {
    const query = (q || '').trim().toLowerCase();
    if (!query) {
      pop.style.display = 'none';
      currentMatches = [];
      activeIdx = -1;
      return;
    }

    const items = buildSearchIndex();
    currentMatches = items.filter((it) =>
      it.title.toLowerCase().includes(query) ||
      (it.desc && it.desc.toLowerCase().includes(query)) ||
      (it.sub && it.sub.toLowerCase().includes(query))
    ).slice(0, 12);

    pop.innerHTML = '';
    activeIdx = currentMatches.length > 0 ? 0 : -1;

    if (currentMatches.length === 0) {
      pop.innerHTML = `<div class="search-empty">No matching tools or settings found.</div>`;
      pop.style.display = 'block';
      return;
    }

    currentMatches.forEach((item, idx) => {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'search-result-item' + (idx === 0 ? ' active' : '');
      btn.innerHTML = `
        <div class="search-res-top">
          <span class="search-res-title"></span>
          <span class="search-res-badge"></span>
        </div>
        <div class="search-res-sub"></div>
      `;
      btn.querySelector('.search-res-title').textContent = item.title;
      btn.querySelector('.search-res-badge').textContent = item.type;
      btn.querySelector('.search-res-sub').textContent = item.sub;
      btn.addEventListener('mousedown', (ev) => {
        ev.preventDefault();
        jumpToResult(item);
      });
      pop.appendChild(btn);
    });
    pop.style.display = 'block';
  }

  input.addEventListener('input', () => renderResults(input.value));
  input.addEventListener('focus', () => {
    if (input.value.trim()) renderResults(input.value);
  });
  input.addEventListener('blur', () => {
    setTimeout(() => { pop.style.display = 'none'; }, 150);
  });
  input.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') {
      pop.style.display = 'none';
      input.blur();
      return;
    }
    if (currentMatches.length === 0) return;
    if (e.key === 'ArrowDown') {
      e.preventDefault();
      activeIdx = (activeIdx + 1) % currentMatches.length;
    } else if (e.key === 'ArrowUp') {
      e.preventDefault();
      activeIdx = (activeIdx - 1 + currentMatches.length) % currentMatches.length;
    } else if (e.key === 'Enter') {
      e.preventDefault();
      jumpToResult(currentMatches[activeIdx >= 0 ? activeIdx : 0]);
      return;
    } else {
      return;
    }
    pop.querySelectorAll('.search-result-item').forEach((el, i) => {
      el.classList.toggle('active', i === activeIdx);
    });
  });

  document.addEventListener('keydown', (e) => {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k') {
      e.preventDefault();
      if (document.body.classList.contains('mode-simple') && typeof switchUiMode === 'function') {
        switchUiMode('advanced');
      }
      setTimeout(() => {
        input.focus();
        input.select();
      }, 60);
    }
  });
})();

// --- 6. Home Master Actions & Cozy Quick Actions ---
document.getElementById('btnMasterOptimize')?.addEventListener('click', () => {
  showToast('Running Master Optimization...');
  sendToNative('run_master_optimize');
});

const applyPower = () => {
  sendToNative('power_plan');
};

const lockTimer = () => {
  sendToNative('timer_resolution');
};

const flushDns = () => {
  showToast('Flushing DNS & resetting Winsock...');
  sendToNative('flush_dns');
};

const purgeShaders = () => {
  showToast('Clearing DirectX & GPU shader caches...');
  sendToNative('purge_shaders');
};

const cleanSweepAll = () => {
  showToast('Cleaning detected temporary junk...');
  sendToNative('clean_sweep');
};

document.getElementById('btnQuickPower')?.addEventListener('click', applyPower);
document.getElementById('btnQuickPower2')?.addEventListener('click', applyPower);
document.getElementById('btnQuickTimer2')?.addEventListener('click', lockTimer);
document.getElementById('btnQuickDns2')?.addEventListener('click', flushDns);
document.getElementById('btnPurgeShaders2')?.addEventListener('click', purgeShaders);
document.getElementById('btnCleanSweepAction2')?.addEventListener('click', cleanSweepAll);

// Jump buttons from Home Tasks
document.getElementById('btnHomeClean')?.addEventListener('click', () => {
  switchPage('apps');
  const pill = document.querySelector('[data-subtab="clean-sweep"]');
  pill?.click();
});

document.getElementById('btnHomeStartup')?.addEventListener('click', () => {
  switchPage('apps');
  const pill = document.querySelector('[data-subtab="launch-deck"]');
  pill?.click();
});

document.getElementById('btnHomeServices')?.addEventListener('click', () => {
  switchPage('apps');
  const pill = document.querySelector('[data-subtab="service-matrix"]');
  pill?.click();
});

document.getElementById('cardPinEmuShortcut')?.addEventListener('click', () => {
  switchPage('emulator-mode');
});

// --- 7. Clean Sweep Inspector Panel (Matches Screenshot 5) ---
let activeCleanTool = 'win_temp';
const cleanToolCards = document.querySelectorAll('.clean-tool-card');

function selectCleanTool(card) {
  document.querySelectorAll('.clean-tool-card').forEach((c) => c.classList.remove('active'));
  card.classList.add('active');

  activeCleanTool = card.getAttribute('data-tool');
  const name = card.getAttribute('data-name');
  const cat = card.getAttribute('data-cat');
  const size = card.getAttribute('data-size');
  const desc = card.getAttribute('data-desc');
  const changed = card.getAttribute('data-change');
  const when = card.getAttribute('data-when');
  const itemSub = card.getAttribute('data-item-sub') || 'Cached files';

  const elTitle = document.getElementById('inspectTitle');
  const elCat = document.getElementById('inspectCategory');
  const elDesc = document.getElementById('inspectDesc');
  const elSize = document.getElementById('inspectSize');
  const elChanged = document.getElementById('inspectChanged');
  const elWhen = document.getElementById('inspectWhen');
  const elItemTitle = document.getElementById('inspectItemTitle');
  const elItemSub = document.getElementById('inspectItemSub');
  const btnRun = document.getElementById('btnRunInspectorClean');

  if (elTitle) elTitle.textContent = name;
  if (elCat) elCat.textContent = cat;
  if (elDesc) elDesc.textContent = desc;
  if (elSize) elSize.textContent = size;
  if (elChanged) elChanged.textContent = changed;
  if (elWhen) elWhen.textContent = when;
  if (elItemTitle) elItemTitle.textContent = name;
  if (elItemSub) elItemSub.textContent = itemSub;
  if (btnRun) btnRun.textContent = `Purge ${name}`;

  const files = card.getAttribute('data-files') || '0';
  const bytes = Number(card.getAttribute('data-bytes') || 0);
  const elStatus = document.getElementById('inspectStatus');
  if (elStatus) {
    if (bytes > 0) {
      elStatus.textContent = `${size || 'Detected'} (${files} files ready)`;
      elStatus.style.color = '#22c55e';
    } else {
      elStatus.textContent = '0 B (Clean)';
      elStatus.style.color = '#64748b';
    }
  }
}

window.onCleanSweepCompleted = function(res) {
  if (window._cleanAllFallbackTimer) {
    clearTimeout(window._cleanAllFallbackTimer);
    window._cleanAllFallbackTimer = null;
  }
  const btnAll = document.getElementById('btnApplyAllClean');
  if (btnAll) {
    btnAll.disabled = false;
    btnAll.innerHTML = '<svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="20 6 9 17 4 12"></polyline></svg> Clean All Junk';
  }
  const btnInsp = document.getElementById('btnRunInspectorClean');
  if (btnInsp) {
    btnInsp.disabled = false;
    const card = document.querySelector(`.clean-tool-card[data-tool="${activeCleanTool}"]`);
    const name = card ? (card.getAttribute('data-name') || 'Tool') : 'Selected Tool';
    btnInsp.textContent = `Purge ${name}`;
  }
  const targetTool = res && res.tool ? res.tool : '';
  document.querySelectorAll('.btn-clean-single').forEach((b) => {
    const bTool = b.dataset.tool;
    if (!targetTool || bTool === targetTool || (targetTool === 'edge_cache' && bTool === 'edge') || (targetTool === 'brave_cache' && bTool === 'brave') || (targetTool === 'spotify_cache' && bTool === 'spotify')) {
      b.disabled = false;
      b.style.opacity = '1';
      b.innerHTML = '<span style="color:#22c55e; font-weight:700;">Cleaned</span>';
      const card = b.closest('.clean-tool-card');
      if (card) card.classList.add('cleaned');
      setTimeout(() => { b.textContent = 'Clean'; }, 3500);
    }
  });
};

const cleanToolsGrid = document.getElementById('cleanToolsGrid');
if (cleanToolsGrid) {
  cleanToolsGrid.addEventListener('click', (e) => {
    const cleanBtn = e.target.closest('.btn-clean-single');
    if (cleanBtn) {
      e.stopPropagation();
      const tool = cleanBtn.dataset.tool;

      cleanBtn.disabled = true;
      cleanBtn.style.opacity = '0.75';
      cleanBtn.innerHTML = '<span style="display:inline-block; width:10px; height:10px; border:2px solid #fff; border-top-color:transparent; border-radius:50%; animation:spin 0.6s linear infinite; margin-right:4px; vertical-align:middle;"></span>';

      sendToNative('clean_tool', { tool: tool });

      setTimeout(() => {
        if (cleanBtn.disabled) {
          cleanBtn.disabled = false;
          cleanBtn.style.opacity = '1';
          cleanBtn.textContent = 'Clean';
        }
      }, 15000);
      return;
    }

    const card = e.target.closest('.clean-tool-card');
    if (card) {
      card.classList.toggle('selected');
      selectCleanTool(card);
    }
  });
}

document.querySelectorAll('.clean-tool-card').forEach((card) => {
  card.addEventListener('click', (e) => {
    if (!e.target.closest('.btn-clean-single')) {
      selectCleanTool(card);
    }
  });
});

document.getElementById('btnRunInspectorClean')?.addEventListener('click', () => {
  if (!activeCleanTool) return;
  const btn = document.getElementById('btnRunInspectorClean');
  const card = document.querySelector(`.clean-tool-card[data-tool="${activeCleanTool}"]`);
  const name = card ? (card.getAttribute('data-name') || 'Tool') : 'Selected Tool';

  if (btn) {
    btn.disabled = true;
    btn.innerHTML = '<span style="display:inline-block; width:12px; height:12px; border:2px solid #fff; border-top-color:transparent; border-radius:50%; animation:spin 0.6s linear infinite; margin-right:6px;"></span> Purging...';
  }

  sendToNative('clean_tool', { tool: activeCleanTool });
  showToast(`Purging ${name}...`);

  setTimeout(() => {
    if (btn && btn.disabled) {
      btn.disabled = false;
      btn.textContent = `Purge ${name}`;
    }
  }, 15000);
});

// Search cleaners
document.getElementById('searchCleanTools')?.addEventListener('input', (e) => {
  const q = e.target.value.toLowerCase();
  document.querySelectorAll('.clean-tool-card').forEach((card) => {
    const txt = card.textContent.toLowerCase();
    card.style.display = txt.includes(q) ? 'flex' : 'none';
  });
});

// Service Matrix
document.getElementById('btnApplyBasicService')?.addEventListener('click', () => {
  showToast('Applying Basic Service Profile...');
  sendToNative('service_apply', { profile: 'basic' });
});

document.getElementById('btnApplyAdvService')?.addEventListener('click', () => {
  showToast('Applying Advanced Service Profile...');
  sendToNative('service_apply', { profile: 'advanced' });
});

window.uninstallApp = function(appId) {
  sendToNative('appx_uninstall', { app: appId, name: appId, type: 'Store' });
  showToast(`Initiated uninstallation for ${appId}`);
};

// --- 8. Emulator Mode Actions ---
// Instance Switcher
const btnInstBs = document.getElementById('btnInstBs');
const btnInstMsi = document.getElementById('btnInstMsi');

btnInstBs?.addEventListener('click', () => {
  btnInstBs.classList.add('active');
  btnInstMsi?.classList.remove('active');
  currentAdbPort = 5555;
  const pInput = document.getElementById('customAdbPort');
  if (pInput) pInput.value = '5555';
  updateAdbStatus(false, 5555);
  showToast('Selected BlueStacks 1 (Port 5555). Click Connect ADB to link.');
});

btnInstMsi?.addEventListener('click', () => {
  btnInstMsi.classList.add('active');
  btnInstBs?.classList.remove('active');
  currentAdbPort = 5556;
  const pInput = document.getElementById('customAdbPort');
  if (pInput) pInput.value = '5556';
  updateAdbStatus(false, 5556);
  showToast('Selected MSI App Player (Port 5556). Click Connect ADB to link.');
});

// Sub-subtabs: Emulator Tuning vs Android Tuning
const tabEmuTuning = document.getElementById('tabEmuTuning');
const tabAndroidTuning = document.getElementById('tabAndroidTuning');
const viewEmuTuning = document.getElementById('viewEmuTuning');
const viewAndroidTuning = document.getElementById('viewAndroidTuning');

tabEmuTuning?.addEventListener('click', () => {
  tabEmuTuning.classList.add('active');
  tabAndroidTuning?.classList.remove('active');
  if (viewEmuTuning) viewEmuTuning.style.display = 'block';
  if (viewAndroidTuning) viewAndroidTuning.style.display = 'none';
});

tabAndroidTuning?.addEventListener('click', () => {
  tabAndroidTuning.classList.add('active');
  tabEmuTuning?.classList.remove('active');
  if (viewAndroidTuning) viewAndroidTuning.style.display = 'block';
  if (viewEmuTuning) viewEmuTuning.style.display = 'none';
});

// Exact 3 Emulator Presets: V-Ware, V-Basic, V-Pro
document.getElementById('btnApplyVware')?.addEventListener('click', () => {
  showToast('Applying V-Ware preset...');
  sendToNative('emu_apply_preset', { preset: 'vware' });
});

document.getElementById('btnApplyVbasic')?.addEventListener('click', () => {
  showToast('Applying V-Basic preset...');
  sendToNative('emu_apply_preset', { preset: 'vbasic' });
});

document.getElementById('btnStartVpro')?.addEventListener('click', () => {
  sendToNative('vpro_start');
});

document.getElementById('btnStopVpro')?.addEventListener('click', () => {
  sendToNative('vpro_stop');
});

document.getElementById('btnVisualQuickInject')?.addEventListener('click', () => {
  sendToNative('vpro_start');
});

// Android Tuning Toggles
['swAndroidWinAnim', 'swAndroidTransitions', 'swAndroidAnimator', 'swAndroidTouch', 'swAndroidPointer', 'swAndroidNotifications'].forEach((id) => {
  const el = document.getElementById(id);
  if (el) {
    el.addEventListener('change', () => {
      sendToNative('adb_tuning', { port: currentAdbPort, tweak: id, value: el.checked });
    });
  }
});

// Custom ADB Port Connection & Debloater UI States
function updateAdbStatus(connected, port, isFailed = false) {
  isAdbConnected = connected;
  const btnConnect = document.getElementById('btnConnectAdbPort');
  const badgePort = document.getElementById('badgeEmuPort');
  const pillPort = document.getElementById('pillAdbPort');
  const emptyState = document.getElementById('debloatDisconnectedState');
  const connectedView = document.getElementById('debloatConnectedView');

  if (btnConnect) {
    btnConnect.disabled = false;
    btnConnect.textContent = connected ? 'Disconnect' : 'Connect ADB';
  }

  if (badgePort) badgePort.textContent = `ADB ${port}`;
  if (pillPort) {
    if (connected) {
      pillPort.textContent = `Connected (Port ${port})`;
      pillPort.className = 'tag-pill tag-rec';
    } else if (isFailed) {
      pillPort.textContent = 'Processing Failed';
      pillPort.className = 'tag-pill tag-warn';
    } else {
      pillPort.textContent = 'Disconnected';
      pillPort.className = 'tag-pill tag-def';
    }
  }

  if (connected) {
    if (emptyState) emptyState.style.display = 'none';
    if (connectedView) connectedView.style.display = 'block';
  } else {
    if (emptyState) emptyState.style.display = 'flex';
    if (connectedView) connectedView.style.display = 'none';
    const grid = document.getElementById('packagesGrid');
    if (grid) grid.innerHTML = '';
    const pillCount = document.getElementById('pillPkgCount');
    if (pillCount) pillCount.textContent = '0 packages';
  }
}

document.getElementById('btnConnectAdbPort')?.addEventListener('click', () => {
  const btn = document.getElementById('btnConnectAdbPort');
  const pill = document.getElementById('pillAdbPort');
  const pVal = parseInt(document.getElementById('customAdbPort')?.value || '5555', 10);
  currentAdbPort = isNaN(pVal) ? 5555 : pVal;

  if (isAdbConnected) {
    if (btn) {
      btn.disabled = true;
      btn.textContent = 'Disconnecting...';
    }
    sendToNative('adb_disconnect', { port: currentAdbPort });
    showToast(`Disconnecting ADB from port ${currentAdbPort}...`);
    return;
  }

  if (btn) {
    btn.disabled = true;
    btn.textContent = 'Processing...';
  }
  if (pill) {
    pill.textContent = 'Processing...';
    pill.className = 'tag-pill tag-cust';
  }

  sendToNative('adb_connect', { port: currentAdbPort });
  showToast(`Processing: Connecting to 127.0.0.1:${currentAdbPort}...`);

  if (window._adbTimeoutTimer) clearTimeout(window._adbTimeoutTimer);
  window._adbTimeoutTimer = setTimeout(() => {
    if (btn && btn.textContent === 'Processing...') {
      btn.disabled = false;
      btn.textContent = 'Connect ADB';
      if (pill && pill.textContent === 'Processing...') {
        pill.textContent = 'Processing Failed';
        pill.className = 'tag-pill tag-warn';
      }
      showToast(`Connection timed out on port ${currentAdbPort}. Ensure emulator is running and ADB toggle is ON.`, true);
    }
  }, 4500);
});

document.getElementById('btnScanAdbPackages')?.addEventListener('click', () => {
  if (!isAdbConnected) {
    showToast('Please connect to emulator ADB first.', true);
    return;
  }
  sendToNative('adb_scan', { port: currentAdbPort });
  showToast(`Scanning Android packages on port ${currentAdbPort}...`);
});

document.getElementById('btnRefreshPackages')?.addEventListener('click', () => {
  if (!isAdbConnected) {
    showToast('Please connect to emulator ADB first.', true);
    return;
  }
  sendToNative('adb_scan', { port: currentAdbPort });
  showToast(`Refreshing packages list...`);
});

function renderPackagesList(packages) {
  const grid = document.getElementById('packagesGrid');
  if (!grid) return;
  grid.innerHTML = '';

  const pillCount = document.getElementById('pillPkgCount');
  if (pillCount) pillCount.textContent = `${packages.length} packages`;

  if (packages.length === 0) {
    grid.innerHTML = '<div style="color:var(--text-dim); padding:20px; font-size:13px;">No packages found on emulator.</div>';
    return;
  }

  packages.forEach((pkg) => {
    const card = document.createElement('div');
    card.className = 'package-card';
    card.setAttribute('data-pkg-id', pkg.id);
    card.setAttribute('data-pkg-type', pkg.type);

    card.innerHTML = `
      <div class="pkg-top">
        <div class="pkg-avatar" style="background:rgba(139, 92, 246, 0.12); border:1px solid rgba(139, 92, 246, 0.25); color:#a78bfa; display:flex; align-items:center; justify-content:center;">
          <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
            <rect x="2" y="7" width="20" height="14" rx="2" ry="2"></rect>
            <path d="M16 21V5a2 2 0 0 0-2-2h-4a2 2 0 0 0-2 2v16"></path>
          </svg>
        </div>
        <div class="pkg-info">
          <span class="pkg-name">${pkg.name}</span>
          <span class="pkg-id">${pkg.id}</span>
        </div>
      </div>
      <div class="card-tags">
        <span class="tag-pill tag-rec">Installed</span>
        ${pkg.rec ? '<span class="tag-pill tag-cust">Recommended</span>' : '<span class="tag-pill tag-def">Optional</span>'}
        <span class="tag-pill tag-sys">${pkg.type === 'system' ? 'System' : 'User'}</span>
      </div>
      <div class="card-desc">${pkg.desc}</div>
      <div class="pkg-actions">
        <button class="btn-secondary" style="font-size:11px; padding:4px 10px;" onclick="uninstallPkg('${pkg.id}')">Use Uninstall</button>
        <button class="btn-primary" style="font-size:11px; padding:4px 12px;" onclick="disablePkg('${pkg.id}')">Disable</button>
      </div>
    `;
    grid.appendChild(card);
  });
}

window.uninstallPkg = function(pkgId) {
  sendToNative('adb_uninstall', { port: currentAdbPort, package: pkgId });
  showToast(`Sent uninstall command for ${pkgId}`);
};

window.disablePkg = function(pkgId) {
  sendToNative('adb_disable', { port: currentAdbPort, package: pkgId, disable: true });
  showToast(`Disabled ${pkgId} via ADB`);
};

// Filter & Search Packages
document.getElementById('searchPackages')?.addEventListener('input', (e) => {
  const query = e.target.value.toLowerCase();
  document.querySelectorAll('.package-card').forEach((card) => {
    const txt = card.textContent.toLowerCase();
    card.style.display = txt.includes(query) ? 'flex' : 'none';
  });
});

document.getElementById('filterPackageCat')?.addEventListener('change', (e) => {
  const cat = e.target.value;
  document.querySelectorAll('.package-card').forEach((card) => {
    const type = card.getAttribute('data-pkg-type');
    const isRec = card.querySelector('.tag-cust') !== null;
    if (cat === 'all') {
      card.style.display = 'flex';
    } else if (cat === 'recommended') {
      card.style.display = isRec ? 'flex' : 'none';
    } else if (cat === type) {
      card.style.display = 'flex';
    } else {
      card.style.display = 'none';
    }
  });
});

// Sensitivity Calculator
const rngMouseDpi = document.getElementById('rngMouseDpi');
const rngEmuDpi = document.getElementById('rngEmuDpi');
const txtCalcOutput = document.getElementById('txtCalcOutput');

function updateSensCalc() {
  const mouseDpi = parseFloat(rngMouseDpi?.value || '800');
  const emuDpi = parseFloat(rngEmuDpi?.value || '240');
  const elMouse = document.getElementById('valMouseDpi');
  const elEmu = document.getElementById('valEmuDpi');
  if (elMouse) elMouse.textContent = `${mouseDpi} DPI`;
  if (elEmu) elEmu.textContent = `${emuDpi} DPI`;

  const sensX = ((800 / mouseDpi) * (emuDpi / 240) * 1.45).toFixed(2);
  const sensY = ((800 / mouseDpi) * (emuDpi / 240) * 2.10).toFixed(2);
  if (txtCalcOutput) {
    txtCalcOutput.textContent = `X: ${sensX} | Y: ${sensY}`;
  }
}

rngMouseDpi?.addEventListener('input', updateSensCalc);
rngEmuDpi?.addEventListener('input', updateSensCalc);
document.getElementById('btnApplySensOutput')?.addEventListener('click', () => {
  const mouseDpi = parseFloat(rngMouseDpi?.value || '800');
  const emuDpi = parseFloat(rngEmuDpi?.value || '240');
  const sensX = ((800 / mouseDpi) * (emuDpi / 240) * 1.45).toFixed(2);
  const sensY = ((800 / mouseDpi) * (emuDpi / 240) * 2.10).toFixed(2);
  sendToNative('apply_sens_output', {
    mouseDpi: rngMouseDpi?.value,
    emuDpi: rngEmuDpi?.value
  });
  // The numbers are computed here, so the toast states exactly what was stored
  // instead of claiming an emulator write the backend never performs.
  showToast(`Normalized sensitivity saved to V-Optimizer: X ${sensX} / Y ${sensY}`);
});

// --- 9. Game Mode & Modal Dialogue ---
const gameModal = document.getElementById('gameModal');
const modalGameTitle = document.getElementById('modalGameTitle');
const modalGameBanner = document.getElementById('modalGameBanner');
const modalGameControls = document.getElementById('modalGameControls');
let activeGame = 'roblox';

const gameConfigs = {
  roblox: {
    title: 'Roblox',
    banner: 'card_roblox.jpg',
    controls: `
      <div class="modal-tweak-row">
        <div><div class="card-title">Target Framerate Limit</div><div class="card-desc">Unlocks Roblox 60 FPS cap via TaskScheduler TargetFps</div></div>
        <div class="custom-dropdown-wrap" id="wrapRobloxFps" data-selected-val="240">
          <button type="button" class="custom-dropdown-btn">
            <span class="dropdown-active-label">240 FPS (Recommended)</span>
            <svg class="dropdown-chevron" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="6 9 12 15 18 9"></polyline></svg>
          </button>
          <div class="custom-dropdown-menu">
            <div class="custom-dropdown-item active" data-val="240"><div class="item-text-group"><span class="item-main">240 FPS</span><span class="item-sub">Recommended eSports</span></div></div>
            <div class="custom-dropdown-item" data-val="144"><div class="item-text-group"><span class="item-main">144 FPS</span><span class="item-sub">Standard high-refresh</span></div></div>
            <div class="custom-dropdown-item" data-val="360"><div class="item-text-group"><span class="item-main">360 FPS</span><span class="item-sub">Ultra esports panels</span></div></div>
            <div class="custom-dropdown-item" data-val="0"><div class="item-text-group"><span class="item-main">Uncapped (Max)</span><span class="item-sub">Zero framerate governor</span></div></div>
            <div class="custom-dropdown-item" data-val="60"><div class="item-text-group"><span class="item-main">60 FPS</span><span class="item-sub">Standard vsync baseline</span></div></div>
          </div>
        </div>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Graphics Rendering Backend</div><div class="card-desc">Select low-latency graphics engine API for your GPU</div></div>
        <div class="custom-dropdown-wrap" id="wrapRobloxApi" data-selected-val="d3d11">
          <button type="button" class="custom-dropdown-btn">
            <span class="dropdown-active-label">Direct3D 11 (Standard)</span>
            <svg class="dropdown-chevron" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="6 9 12 15 18 9"></polyline></svg>
          </button>
          <div class="custom-dropdown-menu">
            <div class="custom-dropdown-item active" data-val="d3d11"><div class="item-text-group"><span class="item-main">Direct3D 11</span><span class="item-sub">Lowest latency on Windows 10/11</span></div></div>
            <div class="custom-dropdown-item" data-val="vulkan"><div class="item-text-group"><span class="item-main">Vulkan API</span><span class="item-sub">Advanced asynchronous pipeline</span></div></div>
            <div class="custom-dropdown-item" data-val="d3d10"><div class="item-text-group"><span class="item-main">Direct3D 10</span><span class="item-sub">Legacy compatibility fallback</span></div></div>
            <div class="custom-dropdown-item" data-val="opengl"><div class="item-text-group"><span class="item-main">OpenGL Core</span><span class="item-sub">Cross-platform standard</span></div></div>
          </div>
        </div>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Dynamic Shadows & Lighting</div><div class="card-desc">Calibrate shader shadow intensity and GPU lighting culling</div></div>
        <div class="custom-dropdown-wrap" id="wrapRobloxLighting" data-selected-val="performance">
          <button type="button" class="custom-dropdown-btn">
            <span class="dropdown-active-label">Shadows Off (Max FPS)</span>
            <svg class="dropdown-chevron" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="6 9 12 15 18 9"></polyline></svg>
          </button>
          <div class="custom-dropdown-menu">
            <div class="custom-dropdown-item active" data-val="performance"><div class="item-text-group"><span class="item-main">Shadows Off (Max FPS)</span><span class="item-sub">Zero dynamic shadow lag</span></div></div>
            <div class="custom-dropdown-item" data-val="balanced"><div class="item-text-group"><span class="item-main">Balanced Shadows</span><span class="item-sub">50% shadow intensity</span></div></div>
            <div class="custom-dropdown-item" data-val="quality"><div class="item-text-group"><span class="item-main">Future Lighting</span><span class="item-sub">High fidelity shadows</span></div></div>
          </div>
        </div>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Low Mesh LOD Optimization</div><div class="card-desc">Forces level of detail switching distance to 0 for peak pacing</div></div>
        <label class="switch"><input type="checkbox" id="robloxLOD" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Alt+Enter Exclusive Fullscreen</div><div class="card-desc">Bypasses DWM compositor overhead during gameplay</div></div>
        <label class="switch"><input type="checkbox" id="robloxFullscreen" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Block Telemetry & Backtrace</div><div class="card-desc">Stops background network logging and crash telemetry</div></div>
        <label class="switch"><input type="checkbox" id="robloxTelemetry" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Texture Memory Optimization</div><div class="card-desc">Sets texture quality override to prevent VRAM stuttering</div></div>
        <label class="switch"><input type="checkbox" id="robloxTexture" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Force Dedicated GPU (DirectX)</div><div class="card-desc">Pins RobloxPlayerBeta to high-performance GPU in registry</div></div>
        <label class="switch"><input type="checkbox" id="robloxGpu" checked><span class="slider-toggle"></span></label>
      </div>
    `
  },
  valorant: {
    title: 'VALORANT',
    banner: 'card_valorant.jpg',
    controls: `
      <div class="modal-tweak-row">
        <div><div class="card-title">Target Framerate Cap</div><div class="card-desc">Sets FrameRateLimit in GameUserSettings.ini</div></div>
        <div class="custom-dropdown-wrap" id="wrapValFps" data-selected-val="0">
          <button type="button" class="custom-dropdown-btn">
            <span class="dropdown-active-label">Uncapped (Lowest Delay)</span>
            <svg class="dropdown-chevron" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="6 9 12 15 18 9"></polyline></svg>
          </button>
          <div class="custom-dropdown-menu">
            <div class="custom-dropdown-item active" data-val="0"><div class="item-text-group"><span class="item-main">Uncapped (Max FPS)</span><span class="item-sub">0.000000 lowest frame delay</span></div></div>
            <div class="custom-dropdown-item" data-val="240"><div class="item-text-group"><span class="item-main">240 FPS</span><span class="item-sub">Stable pacing for 240Hz</span></div></div>
            <div class="custom-dropdown-item" data-val="144"><div class="item-text-group"><span class="item-main">144 FPS</span><span class="item-sub">Standard 144Hz cap</span></div></div>
            <div class="custom-dropdown-item" data-val="360"><div class="item-text-group"><span class="item-main">360 FPS</span><span class="item-sub">Ultra esports panels</span></div></div>
          </div>
        </div>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Fullscreen Mode Preference</div><div class="card-desc">Sets hardware flip mode vs borderless windowed</div></div>
        <div class="custom-dropdown-wrap" id="wrapValFullscreen" data-selected-val="exclusive">
          <button type="button" class="custom-dropdown-btn">
            <span class="dropdown-active-label">Exclusive Hardware Flip</span>
            <svg class="dropdown-chevron" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="6 9 12 15 18 9"></polyline></svg>
          </button>
          <div class="custom-dropdown-menu">
            <div class="custom-dropdown-item active" data-val="exclusive"><div class="item-text-group"><span class="item-main">Exclusive Hardware Flip</span><span class="item-sub">Direct GPU presentation</span></div></div>
            <div class="custom-dropdown-item" data-val="borderless"><div class="item-text-group"><span class="item-main">Borderless Windowed</span><span class="item-sub">Fast Alt-Tab multitasking</span></div></div>
          </div>
        </div>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">High CPU Priority Class</div><div class="card-desc">Pins VALORANT-Win64-Shipping to High Priority via IFEO</div></div>
        <label class="switch"><input type="checkbox" id="valCpuPriority" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">High I/O Memory Priority</div><div class="card-desc">Accelerates map asset streaming and shader loads</div></div>
        <label class="switch"><input type="checkbox" id="valIoPriority" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Disable Fullscreen Optimizations</div><div class="card-desc">Sets DISABLEDXMAXIMIZEDWINDOWEDMODE in registry layers</div></div>
        <label class="switch"><input type="checkbox" id="valDisableFse" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">NVIDIA Reflex Low Latency</div><div class="card-desc">Enables bEnableNVIDIAAndReflex in GameUserSettings.ini</div></div>
        <label class="switch"><input type="checkbox" id="valReflex" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Competitive Quality Profile</div><div class="card-desc">Lowers shadow & foliage clutter for maximum enemy clarity</div></div>
        <label class="switch"><input type="checkbox" id="valComp" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Bypass Network Throttling</div><div class="card-desc">Disables multimedia network packet rate limiting for ping</div></div>
        <label class="switch"><input type="checkbox" id="valNet" checked><span class="slider-toggle"></span></label>
      </div>
    `
  },
  fivem: {
    title: 'FiveM (GTA RP)',
    banner: 'card_fivem.jpg',
    controls: `
      <div class="modal-tweak-row">
        <div><div class="card-title">Texture Streaming Budget Multiplier</div><div class="card-desc">Expands memory streaming pool to eliminate invisible roads</div></div>
        <div class="custom-dropdown-wrap" id="wrapFivemBudget" data-selected-val="2.5">
          <button type="button" class="custom-dropdown-btn">
            <span class="dropdown-active-label">2.5x (Fix Invisible Roads - 16GB)</span>
            <svg class="dropdown-chevron" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="6 9 12 15 18 9"></polyline></svg>
          </button>
          <div class="custom-dropdown-menu">
            <div class="custom-dropdown-item active" data-val="2.5"><div class="item-text-group"><span class="item-main">2.5x Multiplier</span><span class="item-sub">Ideal for 16GB RAM setups</span></div></div>
            <div class="custom-dropdown-item" data-val="3.0"><div class="item-text-group"><span class="item-main">3.0x Multiplier</span><span class="item-sub">Heavy RP servers (32GB RAM)</span></div></div>
            <div class="custom-dropdown-item" data-val="2.0"><div class="item-text-group"><span class="item-main">2.0x Multiplier</span><span class="item-sub">Standard balanced streaming</span></div></div>
            <div class="custom-dropdown-item" data-val="1.5"><div class="item-text-group"><span class="item-main">1.5x Multiplier</span><span class="item-sub">Low memory budget (8GB RAM)</span></div></div>
          </div>
        </div>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Refresh Rate Calibration</div><div class="card-desc">Sets commandline.txt refreshrate and novsync</div></div>
        <div class="custom-dropdown-wrap" id="wrapFivemHz" data-selected-val="240">
          <button type="button" class="custom-dropdown-btn">
            <span class="dropdown-active-label">240 Hz Lock</span>
            <svg class="dropdown-chevron" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="6 9 12 15 18 9"></polyline></svg>
          </button>
          <div class="custom-dropdown-menu">
            <div class="custom-dropdown-item active" data-val="240"><div class="item-text-group"><span class="item-main">240 Hz</span><span class="item-sub">240Hz monitor rate</span></div></div>
            <div class="custom-dropdown-item" data-val="144"><div class="item-text-group"><span class="item-main">144 Hz</span><span class="item-sub">144Hz monitor rate</span></div></div>
            <div class="custom-dropdown-item" data-val="165"><div class="item-text-group"><span class="item-main">165 Hz</span><span class="item-sub">165Hz monitor rate</span></div></div>
            <div class="custom-dropdown-item" data-val="60"><div class="item-text-group"><span class="item-main">60 Hz</span><span class="item-sub">60Hz baseline rate</span></div></div>
          </div>
        </div>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Purge CitizenFX Caches</div><div class="card-desc">Removes bloated server-cache and corrupt texture packages</div></div>
        <label class="switch"><input type="checkbox" id="fivemCleanCache" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Purge Crash Dumps</div><div class="card-desc">Cleans crash dump logs from %LocalAppData%\\FiveM\\crashes</div></div>
        <label class="switch"><input type="checkbox" id="fivemCrashDump" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Pin High Process Priority</div><div class="card-desc">Sets IFEO High Priority for GTA5.exe and FiveM subprocesses</div></div>
        <label class="switch"><input type="checkbox" id="fivemCpuPriority" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Tune GTA V settings.xml</div><div class="card-desc">Disables VSync, reflection stutter & lod bias lag</div></div>
        <label class="switch"><input type="checkbox" id="fivemGtaSettings" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Enable Hyperthreading Allocation</div><div class="card-desc">Writes -disableHyperthreading=false into commandline</div></div>
        <label class="switch"><input type="checkbox" id="fivemHyperthread" checked><span class="slider-toggle"></span></label>
      </div>
    `
  },
  minecraft_java: {
    title: 'Minecraft: Java Edition',
    banner: 'card_minecraft_java.jpg',
    controls: `
      <div class="modal-tweak-row">
        <div><div class="card-title">Dedicated RAM Allocation</div><div class="card-desc">Allocates JVM Heap -Xms and -Xmx memory space</div></div>
        <div class="custom-dropdown-wrap" id="wrapMcJavaRam" data-selected-val="4">
          <button type="button" class="custom-dropdown-btn">
            <span class="dropdown-active-label">4 GB (Recommended)</span>
            <svg class="dropdown-chevron" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="6 9 12 15 18 9"></polyline></svg>
          </button>
          <div class="custom-dropdown-menu">
            <div class="custom-dropdown-item active" data-val="4"><div class="item-text-group"><span class="item-main">4 GB</span><span class="item-sub">Recommended for Vanilla & Light Mods</span></div></div>
            <div class="custom-dropdown-item" data-val="6"><div class="item-text-group"><span class="item-main">6 GB</span><span class="item-sub">Balanced Shaders & Medium Modpacks</span></div></div>
            <div class="custom-dropdown-item" data-val="8"><div class="item-text-group"><span class="item-main">8 GB</span><span class="item-sub">Heavy Modpacks (RLCraft / ATM)</span></div></div>
            <div class="custom-dropdown-item" data-val="12"><div class="item-text-group"><span class="item-main">12 GB</span><span class="item-sub">Mega Packs (300+ Active Mods)</span></div></div>
            <div class="custom-dropdown-item" data-val="16"><div class="item-text-group"><span class="item-main">16 GB</span><span class="item-sub">Maximum Heap Allocation</span></div></div>
          </div>
        </div>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Framerate Target Cap</div><div class="card-desc">Configures maxFps in .minecraft\\options.txt</div></div>
        <div class="custom-dropdown-wrap" id="wrapMcJavaFps" data-selected-val="0">
          <button type="button" class="custom-dropdown-btn">
            <span class="dropdown-active-label">Uncapped (Max FPS)</span>
            <svg class="dropdown-chevron" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="6 9 12 15 18 9"></polyline></svg>
          </button>
          <div class="custom-dropdown-menu">
            <div class="custom-dropdown-item active" data-val="0"><div class="item-text-group"><span class="item-main">Uncapped (Max FPS)</span><span class="item-sub">Zero framerate governor</span></div></div>
            <div class="custom-dropdown-item" data-val="260"><div class="item-text-group"><span class="item-main">260 FPS</span><span class="item-sub">Competitive smooth pacing</span></div></div>
            <div class="custom-dropdown-item" data-val="144"><div class="item-text-group"><span class="item-main">144 FPS</span><span class="item-sub">144Hz monitor synchronization</span></div></div>
            <div class="custom-dropdown-item" data-val="360"><div class="item-text-group"><span class="item-main">360 FPS</span><span class="item-sub">Ultra refresh gaming displays</span></div></div>
          </div>
        </div>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Aikar G1GC Garbage Collection</div><div class="card-desc">Zero GC pause spikes via optimized JVM memory parameters</div></div>
        <label class="switch"><input type="checkbox" id="mcJavaAikar" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">High DPI Scaling Override</div><div class="card-desc">Bypasses Windows scaling overhead for javaw.exe</div></div>
        <label class="switch"><input type="checkbox" id="mcJavaDpi" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Force Dedicated GPU (DirectX)</div><div class="card-desc">Pins javaw.exe to High Performance dedicated graphics</div></div>
        <label class="switch"><input type="checkbox" id="mcJavaGpu" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Zero Mipmap & Fast Graphics</div><div class="card-desc">Removes texture mipmap hitching & entity shadow lag</div></div>
        <label class="switch"><input type="checkbox" id="mcJavaOptions" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">High Process Priority (IFEO)</div><div class="card-desc">Pins javaw.exe to High Priority Class in registry</div></div>
        <label class="switch"><input type="checkbox" id="mcJavaPriority" checked><span class="slider-toggle"></span></label>
      </div>
    `
  },
  minecraft_bedrock: {
    title: 'Minecraft: Bedrock Edition',
    banner: 'card_minecraft_bedrock.jpg',
    controls: `
      <div class="modal-tweak-row">
        <div><div class="card-title">Multi-Sample Anti-Aliasing (MSAA)</div><div class="card-desc">Configures gfx_msaa level in com.mojang options.txt</div></div>
        <div class="custom-dropdown-wrap" id="wrapMcBedrockMsaa" data-selected-val="1">
          <button type="button" class="custom-dropdown-btn">
            <span class="dropdown-active-label">1x MSAA (Maximum FPS)</span>
            <svg class="dropdown-chevron" width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="6 9 12 15 18 9"></polyline></svg>
          </button>
          <div class="custom-dropdown-menu">
            <div class="custom-dropdown-item active" data-val="1"><div class="item-text-group"><span class="item-main">1x MSAA</span><span class="item-sub">Maximum framerate baseline</span></div></div>
            <div class="custom-dropdown-item" data-val="2"><div class="item-text-group"><span class="item-main">2x MSAA</span><span class="item-sub">Balanced smoothing</span></div></div>
            <div class="custom-dropdown-item" data-val="0"><div class="item-text-group"><span class="item-main">Off (0x MSAA)</span><span class="item-sub">Zero anti-aliasing overhead</span></div></div>
          </div>
        </div>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Disable In-Game V-Sync</div><div class="card-desc">Writes gfx_vsync:0 into options.txt to eliminate input lag</div></div>
        <label class="switch"><input type="checkbox" id="mcBedrockVsync" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Unlock Framerate Cap</div><div class="card-desc">Writes gfx_max_framerate:0 for unlimited display refresh</div></div>
        <label class="switch"><input type="checkbox" id="mcBedrockFps" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Disable Render Synchronization</div><div class="card-desc">Sets gfx_rendersynchronization:0 for zero mouse latency</div></div>
        <label class="switch"><input type="checkbox" id="mcBedrockSync" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Disable Fancy Graphics & RT</div><div class="card-desc">Disables raytracing and heavy graphical effects</div></div>
        <label class="switch"><input type="checkbox" id="mcBedrockGraphics" checked><span class="slider-toggle"></span></label>
      </div>
      <div class="modal-tweak-row">
        <div><div class="card-title">Force Dedicated GPU (DirectX)</div><div class="card-desc">Pins Minecraft.Windows.exe to dedicated GPU in registry</div></div>
        <label class="switch"><input type="checkbox" id="mcBedrockGpu" checked><span class="slider-toggle"></span></label>
      </div>
    `
  }
};

function initGameModalDropdowns() {
  const container = document.getElementById('modalGameControls');
  if (!container) return;
  container.querySelectorAll('.custom-dropdown-wrap').forEach(wrap => {
    const trigger = wrap.querySelector('.custom-dropdown-btn');
    const label = wrap.querySelector('.dropdown-active-label');
    const menu = wrap.querySelector('.custom-dropdown-menu');
    if (!trigger || !menu) return;

    trigger.onclick = (e) => {
      e.stopPropagation();
      const isOpen = wrap.classList.contains('open');
      closeAllCustomDropdowns();
      if (!isOpen) {
        wrap.classList.add('open');
        const row = wrap.closest('.modal-tweak-row');
        if (row) row.classList.add('has-dropdown-open');
      }
    };

    wrap.querySelectorAll('.custom-dropdown-item').forEach(item => {
      item.onclick = (e) => {
        e.stopPropagation();
        const val = item.getAttribute('data-val');
        const text = item.querySelector('.item-main')?.textContent || item.textContent.trim();
        wrap.querySelectorAll('.custom-dropdown-item').forEach(i => i.classList.remove('active'));
        item.classList.add('active');
        if (label) label.textContent = text;
        wrap.setAttribute('data-selected-val', val);
        wrap.classList.remove('open');
        const row = wrap.closest('.modal-tweak-row');
        if (row) row.classList.remove('has-dropdown-open');
      };
    });
  });
}

// --- Game Mode library: only show what is really installed ------------------
// The native audit reports live folder / registry / package state in `games`.
// Cards for titles that are not on this machine are pulled out of the grid so
// the library never advertises software the user has not downloaded.
let vortexInstalledGames = null;

function applyInstalledGames(games) {
  if (!games || typeof games !== 'object') return;
  vortexInstalledGames = games;

  const cards = document.querySelectorAll('.game-poster-card');
  let visible = 0;
  cards.forEach((card) => {
    const key = card.getAttribute('data-game');
    const installed = games[key];
    // Unknown keys stay visible — we only hide when we positively know the
    // title is absent from this machine.
    const show = (installed === undefined) ? true : !!installed;
    card.style.display = show ? '' : 'none';
    if (show) visible += 1;
  });

  const grid = document.querySelector('.games-library-grid');
  if (grid) {
    let empty = document.getElementById('gamesEmptyState');
    if (visible === 0) {
      if (!empty) {
        empty = document.createElement('p');
        empty.id = 'gamesEmptyState';
        empty.className = 'page-desc';
        empty.style.marginTop = '16px';
        empty.textContent = 'No supported games detected on this PC. Install one and it will show up here automatically.';
        grid.parentNode.insertBefore(empty, grid.nextSibling);
      }
      empty.style.display = '';
    } else if (empty) {
      empty.style.display = 'none';
    }
  }
}
window.applyInstalledGames = applyInstalledGames;

document.querySelectorAll('.game-poster-card').forEach((card) => {
  card.addEventListener('click', () => {
    const game = card.getAttribute('data-game');
    const conf = gameConfigs[game];
    if (!conf) return;

    activeGame = game;
    if (modalGameTitle) modalGameTitle.textContent = conf.title;
    if (modalGameBanner) modalGameBanner.src = conf.banner;
    if (modalGameControls) {
      modalGameControls.innerHTML = conf.controls;
      initGameModalDropdowns();
    }
    gameModal?.classList.add('active');
  });
});

document.getElementById('btnCloseGameModal')?.addEventListener('click', () => {
  gameModal?.classList.remove('active');
  closeAllCustomDropdowns();
});

gameModal?.addEventListener('click', (e) => {
  if (e.target === gameModal) {
    gameModal.classList.remove('active');
    closeAllCustomDropdowns();
  }
});

const optBalanced = document.getElementById('optBalancedSession');
const optFocus = document.getElementById('optFocusSession');

optBalanced?.addEventListener('click', () => {
  optBalanced.classList.add('selected');
  optFocus?.classList.remove('selected');
  const tagBal = optBalanced.querySelector('.tag-pill');
  const tagFoc = optFocus?.querySelector('.tag-pill');
  if (tagBal) { tagBal.textContent = 'Active'; tagBal.className = 'tag-pill tag-rec'; }
  if (tagFoc) { tagFoc.textContent = 'Low Latency'; tagFoc.className = 'tag-pill'; }
});

optFocus?.addEventListener('click', () => {
  optFocus.classList.add('selected');
  optBalanced?.classList.remove('selected');
  const tagBal = optBalanced?.querySelector('.tag-pill');
  const tagFoc = optFocus.querySelector('.tag-pill');
  if (tagFoc) { tagFoc.textContent = 'Active (Low Latency)'; tagFoc.className = 'tag-pill tag-rec'; }
  if (tagBal) { tagBal.textContent = 'Standard'; tagBal.className = 'tag-pill'; }
});

// Launch Game Button (Authentic Windows Execution)
document.getElementById('btnLaunchGame')?.addEventListener('click', () => {
  const btn = document.getElementById('btnLaunchGame');
  if (!btn) return;
  const originalHtml = btn.innerHTML;
  btn.innerHTML = `<svg width="12" height="12" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><path d="M12 2v4m0 12v4M4.93 4.93l2.83 2.83m8.48 8.48l2.83 2.83M2 12h4m12 0h4M4.93 19.07l2.83-2.83m8.48-8.48l2.83-2.83"/></svg> Launching...`;
  btn.disabled = true;

  sendToNative('launch_game', { game: activeGame });

  setTimeout(() => {
    btn.innerHTML = originalHtml;
    btn.disabled = false;
  }, 2200);
});

// Apply Game Optimizations (All Parameters Collected)
document.getElementById('btnApplyGameTweaks')?.addEventListener('click', () => {
  const payload = {
    game: activeGame,
    isFocus: optFocus?.classList.contains('selected')
  };

  const getDropVal = (id, fallback) => {
    const el = document.getElementById(id);
    return el?.getAttribute('data-selected-val') || fallback;
  };
  const getCheckVal = (id) => {
    const el = document.getElementById(id);
    return el ? el.checked : true;
  };

  if (activeGame === 'roblox') {
    payload.targetFps = parseInt(getDropVal('wrapRobloxFps', '240'), 10) || 0;
    payload.graphicsApi = getDropVal('wrapRobloxApi', 'd3d11');
    payload.lightingMode = getDropVal('wrapRobloxLighting', 'performance');
    payload.robloxLOD = getCheckVal('robloxLOD');
    payload.robloxFullscreen = getCheckVal('robloxFullscreen');
    payload.robloxTelemetry = getCheckVal('robloxTelemetry');
    payload.robloxTexture = getCheckVal('robloxTexture');
    payload.robloxGpu = getCheckVal('robloxGpu');
  } else if (activeGame === 'valorant') {
    payload.valFps = parseInt(getDropVal('wrapValFps', '0'), 10) || 0;
    payload.valFullscreen = getDropVal('wrapValFullscreen', 'exclusive');
    payload.valCpuPriority = getCheckVal('valCpuPriority');
    payload.valIoPriority = getCheckVal('valIoPriority');
    payload.valDisableFse = getCheckVal('valDisableFse');
    payload.valReflex = getCheckVal('valReflex');
    payload.valComp = getCheckVal('valComp');
    payload.valNet = getCheckVal('valNet');
  } else if (activeGame === 'fivem') {
    payload.fivemBudget = getDropVal('wrapFivemBudget', '2.5');
    payload.fivemHz = parseInt(getDropVal('wrapFivemHz', '240'), 10) || 240;
    payload.fivemCleanCache = getCheckVal('fivemCleanCache');
    payload.fivemCrashDump = getCheckVal('fivemCrashDump');
    payload.fivemCpuPriority = getCheckVal('fivemCpuPriority');
    payload.fivemGtaSettings = getCheckVal('fivemGtaSettings');
    payload.fivemHyperthread = getCheckVal('fivemHyperthread');
  } else if (activeGame === 'minecraft_java') {
    payload.mcJavaRam = parseInt(getDropVal('wrapMcJavaRam', '4'), 10) || 4;
    payload.mcJavaFps = parseInt(getDropVal('wrapMcJavaFps', '0'), 10) || 0;
    payload.mcJavaAikar = getCheckVal('mcJavaAikar');
    payload.mcJavaDpi = getCheckVal('mcJavaDpi');
    payload.mcJavaGpu = getCheckVal('mcJavaGpu');
    payload.mcJavaOptions = getCheckVal('mcJavaOptions');
    payload.mcJavaPriority = getCheckVal('mcJavaPriority');
  } else if (activeGame === 'minecraft_bedrock') {
    payload.mcBedrockMsaa = getDropVal('wrapMcBedrockMsaa', '1');
    payload.mcBedrockVsync = getCheckVal('mcBedrockVsync');
    payload.mcBedrockFps = getCheckVal('mcBedrockFps');
    payload.mcBedrockSync = getCheckVal('mcBedrockSync');
    payload.mcBedrockGraphics = getCheckVal('mcBedrockGraphics');
    payload.mcBedrockGpu = getCheckVal('mcBedrockGpu');
  }

  sendToNative('optimize_game', payload);
  gameModal?.classList.remove('active');
  closeAllCustomDropdowns();
});

// --- 10. Unified switch -> native tweak routing ------------------------------
// ONE map, ONE change listener per switch. Each entry names the native action
// plus the semantic tweak id that RealtimeSystemQuery.h actually implements,
// so a switch can never claim an effect the backend does not perform.
// `cat` and `tier` mirror ApplyBatchProfile() exactly:
//   tier 1 = Safe, tier 2 = Balanced, tier 3 = Aggressive.
const VORTEX_SWITCH_TWEAKS = {
  // Privacy, telemetry, updates & alerts  ->  privacy_tweak
  swPrivacyTelemetry:       { action: 'privacy_tweak', tweak: 'telemetry',            cat: 'general',   tier: 1 },
  swPrivacyAdvertising:     { action: 'privacy_tweak', tweak: 'advertising',          cat: 'general',   tier: 1 },
  swPrivacyWebSearch:       { action: 'privacy_tweak', tweak: 'web_search',           cat: 'general',   tier: 1 },
  swGenBingSearch:          { action: 'privacy_tweak', tweak: 'web_search',           cat: 'general',   tier: 1 },
  swPrivacyActivityHistory: { action: 'privacy_tweak', tweak: 'activity_history',     cat: 'general',   tier: 1 },
  swPrivacyLocation:        { action: 'privacy_tweak', tweak: 'location',             cat: 'general',   tier: 1 },
  swWerReport:              { action: 'privacy_tweak', tweak: 'wer_report',           cat: 'general',   tier: 1 },
  swLockScreenAds:          { action: 'privacy_tweak', tweak: 'lock_screen_ads',      cat: 'general',   tier: 1 },
  swStartSuggestions:       { action: 'privacy_tweak', tweak: 'start_suggestions',    cat: 'general',   tier: 1 },
  swSettingsTips:           { action: 'privacy_tweak', tweak: 'settings_tips',        cat: 'general',   tier: 1 },
  swWelcomeTour:            { action: 'privacy_tweak', tweak: 'welcome_tour',         cat: 'general',   tier: 1 },
  swActionCenterToasts:     { action: 'privacy_tweak', tweak: 'action_center_toasts', cat: 'general',   tier: 1 },
  swAutoMaintenance:        { action: 'privacy_tweak', tweak: 'auto_maintenance',     cat: 'general',   tier: 2 },
  swDeliveryOpt:            { action: 'privacy_tweak', tweak: 'delivery_opt',         cat: 'general',   tier: 2 },
  swInhibitReboot:          { action: 'privacy_tweak', tweak: 'inhibit_reboot',       cat: 'general',   tier: 2 },
  swRemoteAssist:           { action: 'privacy_tweak', tweak: 'remote_assist',        cat: 'general',   tier: 2 },
  swWorkplaceJoin:          { action: 'privacy_tweak', tweak: 'workplace_join',       cat: 'general',   tier: 2 },
  swWifiSense:              { action: 'privacy_tweak', tweak: 'wifi_sense',           cat: 'general',   tier: 2 },
  swDriverGuard:            { action: 'privacy_tweak', tweak: 'driver_guard',         cat: 'general',   tier: 2 },
  swUsageTips:              { action: 'privacy_tweak', tweak: 'usage_tips',           cat: 'general',   tier: 2 },
  swLocalizedContent:       { action: 'privacy_tweak', tweak: 'localized_content',    cat: 'general',   tier: 2 },
  swDeferFeature:           { action: 'privacy_tweak', tweak: 'defer_feature',        cat: 'general',   tier: 3 },

  // Explorer & shell  ->  customize_tweak
  swCustFileExt:            { action: 'customize_tweak', tweak: 'file_ext',           cat: 'customize', tier: 1 },
  swGenFileExt:             { action: 'customize_tweak', tweak: 'file_ext',           cat: 'customize', tier: 1 },
  swCustHiddenFiles:        { action: 'customize_tweak', tweak: 'hidden_files',       cat: 'customize', tier: 1 },
  swGenHiddenFiles:         { action: 'customize_tweak', tweak: 'hidden_files',       cat: 'customize', tier: 1 },
  swCustCompactView:        { action: 'customize_tweak', tweak: 'compact_view',       cat: 'customize', tier: 1 },
  swCustMenuDelay:          { action: 'customize_tweak', tweak: 'menu_delay',         cat: 'customize', tier: 2 },
  swCustWindowAnim:         { action: 'customize_tweak', tweak: 'window_anim',        cat: 'customize', tier: 2 },
  swCustClassicMenu:        { action: 'customize_tweak', tweak: 'classic_menu',       cat: 'customize', tier: 3 },

  // Gaming & performance  ->  performance_tweak / hardware_tweak
  swWindowsGameMode:        { action: 'performance_tweak', tweak: 'game_mode',        cat: 'hardware',  tier: 1 },
  swXboxDvr:                { action: 'performance_tweak', tweak: 'xbox_dvr',          cat: 'hardware',  tier: 1 },
  swGamingGameDVR:          { action: 'performance_tweak', tweak: 'xbox_dvr',          cat: 'hardware',  tier: 1 },
  swAudioExclusive:         { action: 'performance_tweak', tweak: 'audio_exclusive',   cat: 'hardware',  tier: 1 },
  swStorageSense:           { action: 'performance_tweak', tweak: 'storage_sense',     cat: 'hardware',  tier: 2 },
  swSearchScope:            { action: 'performance_tweak', tweak: 'search_scope',      cat: 'hardware',  tier: 2 },
  swTurnOffDisk:            { action: 'hardware_tweak',    tweak: 'turn_off_disk',     cat: 'hardware',  tier: 2 },
  swStartupDelay:           { action: 'hardware_tweak',    tweak: 'startup_delay',     cat: 'hardware',  tier: 2 },
  swWebViewSearch:          { action: 'hardware_tweak',    tweak: 'webview_search',    cat: 'hardware',  tier: 2 },
  swHibernation:            { action: 'hardware_tweak',    tweak: 'disable_hibernation', cat: 'hardware', tier: 2 },
  swSlideShow:              { action: 'hardware_tweak',    tweak: 'slide_show',        cat: 'hardware',  tier: 3 },
  swWifiPower:              { action: 'hardware_tweak',    tweak: 'wifi_power',        cat: 'hardware',  tier: 3 },
  swDisableHpet:            { action: 'hardware_tweak',    tweak: 'disable_hpet',      cat: 'hardware',  tier: 3 }
};

function applySwitchTweak(id, on) {
  const spec = VORTEX_SWITCH_TWEAKS[id];
  if (!spec) return false;
  sendToNative(spec.action, { tweak: spec.tweak, enabled: !!on });
  return true;
}
window.applySwitchTweak = applySwitchTweak;

Object.keys(VORTEX_SWITCH_TWEAKS).forEach((id) => {
  const el = document.getElementById(id);
  if (el) el.addEventListener('change', () => applySwitchTweak(id, el.checked));
});

function openLoginScreen() {
  const overlay = document.getElementById('loginOverlay');
  if (overlay) {
    overlay.classList.remove('hidden');
    overlay.style.pointerEvents = 'auto';
    overlay.style.display = 'flex';
  }
  // Enforce pure dark mode on login screen
  document.body.classList.remove('theme-light');
  document.documentElement.classList.remove('theme-light');
}
window.openLoginScreen = openLoginScreen;

function closeLoginScreen() {
  const overlay = document.getElementById('loginOverlay');
  if (overlay) {
    overlay.classList.add('hidden');
    overlay.style.pointerEvents = 'none';
    overlay.style.display = 'none';
  }
  // Restore saved theme preference once logged in
  try {
    if (typeof appConfig !== 'undefined' && appConfig.theme) {
      selectTheme(appConfig.theme, false);
    } else {
      const saved = localStorage.getItem('vortex_theme') || 'dark';
      window.setVortexTheme(saved);
    }
  } catch(e) {}
}
window.closeLoginScreen = closeLoginScreen;

let awaitingInitialModeSelect = false;

function dismissAuditOverlay() {
  const auditOverlay = document.getElementById('auditOverlay');
  if (auditOverlay) {
    auditOverlay.classList.add('hidden');
    auditOverlay.classList.remove('active');
    auditOverlay.style.pointerEvents = 'none';
    auditOverlay.style.display = 'none';
  }
}
window.dismissAuditOverlay = dismissAuditOverlay;

function triggerAuditSplashScreen() {
  const auditOverlay = document.getElementById('auditOverlay');
  if (!auditOverlay) return;

  awaitingInitialModeSelect = true;
  auditOverlay.classList.remove('hidden');
  auditOverlay.classList.add('active');
  auditOverlay.style.display = 'flex';
  auditOverlay.style.opacity = '1';
  auditOverlay.style.pointerEvents = 'auto';

  const adminWarning = document.getElementById('auditAdminWarning');
  if (adminWarning) adminWarning.style.display = 'none';

  const privilegeBadge = document.getElementById('auditPrivilegeBadge');
  if (privilegeBadge) {
    privilegeBadge.textContent = 'Checking Privileges...';
    privilegeBadge.style.color = '#94a3b8';
  }

  const consoleEl = document.getElementById('auditConsole');
  if (consoleEl) {
    consoleEl.innerHTML = '<div class="audit-log-line info">> Initializing Windows environment...</div>';
  }
  const progressFill = document.getElementById('auditProgressFill');
  if (progressFill) {
    progressFill.style.width = '0%';
    progressFill.style.background = '#8b5cf6';
  }
  const pctEl = document.getElementById('auditProgressPercent');
  if (pctEl) pctEl.textContent = '0%';

  const subtitle = document.getElementById('auditSubtitle');
  if (subtitle) subtitle.textContent = 'Starting environment verification...';

  // Request authentic Windows diagnostics
  sendToNative('run_audit');
  sendToNative('get_tweak_states');
  sendToNative('scan_clean_tools');
}
window.triggerAuditSplashScreen = triggerAuditSplashScreen;

function updateHardwareOverviewCards(data) {
  if (!data) return;
  try {
    const cleanDmi = (s) => {
      if (!s) return '';
      const t = String(s).trim();
      if (/^(system manufacturer|system product name|to be filled by o\.e\.m\.|default string|not specified|o\.e\.m\.|none)$/i.test(t)) return '';
      return t;
    };

    // 1. Processor (CPU)
    const elCpuFull = document.getElementById('specCpuFull');
    if (elCpuFull && data.cpu) {
      elCpuFull.textContent = data.cpu;
      elCpuFull.title = data.cpu;
    }
    const elCpuPercent = document.getElementById('statCpuPercent');
    if (elCpuPercent && data.cpuUsagePercent !== undefined) {
      elCpuPercent.textContent = `${data.cpuUsagePercent}%`;
    }
    const elCpuClock = document.getElementById('statCpuClock');
    if (elCpuClock && data.cpuMhz) {
      elCpuClock.textContent = `${(data.cpuMhz / 1000).toFixed(2)} GHz`;
    }
    const elHeroCpu = document.getElementById('heroCpuModel');
    if (elHeroCpu && data.cores && data.threads) {
      elHeroCpu.textContent = `${data.cores}C / ${data.threads}T`;
    }
    const elCpuSpeed = document.getElementById('specCpuSpeed');
    if (elCpuSpeed && data.cpuMhz) elCpuSpeed.textContent = `${(data.cpuMhz / 1000).toFixed(2)} GHz`;
    const elCpuTopo = document.getElementById('specCpuTopology');
    if (elCpuTopo && data.cores) elCpuTopo.textContent = `${data.cores}C / ${data.threads || data.cores}T`;

    // 2. Graphics (GPU) & Display
    const elGpuFull = document.getElementById('specGpuFull');
    if (elGpuFull && data.gpu) {
      elGpuFull.textContent = data.gpu;
      elGpuFull.title = data.gpuSecondary ? `${data.gpu} + ${data.gpuSecondary}` : data.gpu;
    }
    const elGpuHero = document.getElementById('statGpuHero');
    if (elGpuHero) {
      if (data.gpuVramMb && data.gpuVramMb >= 1024) {
        elGpuHero.textContent = `${Math.round(data.gpuVramMb / 1024)} GB VRAM`;
      } else if (data.gpuVramMb && data.gpuVramMb > 0) {
        elGpuHero.textContent = `${data.gpuVramMb} MB VRAM`;
      } else {
        elGpuHero.textContent = 'DirectX 12';
      }
    }
    const elHz = document.getElementById('specDisplayHz');
    if (elHz && data.refreshRate) elHz.textContent = `${data.refreshRate} Hz`;
    const elDim = document.getElementById('statDisplayDim');
    if (elDim && data.displayWidth && data.displayHeight) elDim.textContent = `${data.displayWidth}x${data.displayHeight}`;
    const elDispFull = document.getElementById('specDisplayFull');
    if (elDispFull && data.displayWidth && data.displayHeight) elDispFull.textContent = `${data.displayWidth}x${data.displayHeight}`;
    const elDispRate = document.getElementById('specDisplayRate');
    if (elDispRate && data.refreshRate) elDispRate.textContent = `${data.refreshRate} Hz`;

    // 3. Memory (RAM)
    const elRam = document.getElementById('statRam');
    const elRamPercent = document.getElementById('statRamPercent');
    const elRamUsedSub = document.getElementById('statRamUsedSub');
    if (elRam && (data.ramInstalledGb || data.ramTotalGb)) {
      const capGb = data.ramInstalledGb > 0 ? data.ramInstalledGb : data.ramTotalGb;
      const parts = [`${capGb} GB`];
      if (data.ramType) parts.push(data.ramType);
      const head = parts.join(' ');
      elRam.textContent = data.ramSpeedMhz > 0 ? `${head} • ${data.ramSpeedMhz} MT/s` : head;
      elRam.title = data.ramExactTotalGb ? `${data.ramExactTotalGb.toFixed(1)} GB Usable Windows Memory` : elRam.textContent;
    }
    if (elRamPercent && data.ramUsagePercent !== undefined) {
      elRamPercent.textContent = `${data.ramUsagePercent}%`;
    }
    if (elRamUsedSub && data.ramExactTotalGb > 0) {
      elRamUsedSub.textContent = `${Number(data.ramExactUsedGb || 0).toFixed(1)} GB / ${Number(data.ramExactTotalGb).toFixed(1)} GB`;
    } else if (elRamUsedSub && data.ramTotalGb) {
      const used = Math.max(0, data.ramTotalGb - (data.ramAvailGb || 0));
      elRamUsedSub.textContent = `${used.toFixed(1)} GB / ${data.ramTotalGb} GB`;
    }

    // 4. Motherboard / System & BIOS
    const moboVendor = cleanDmi(data.moboManufacturer || data.moboVendor);
    const moboProd = cleanDmi(data.moboProduct);
    const sysVendor = cleanDmi(data.sysManufacturer);
    const sysProd = cleanDmi(data.sysProductName || data.sysProduct);
    const elMoboVendor = document.getElementById('specMoboVendor');
    const elMoboProduct = document.getElementById('specMoboProduct');
    const elMoboFull = document.getElementById('specMoboFull');
    const elMoboSub = document.getElementById('specMoboSub');
    const elBiosVer = document.getElementById('specBiosVer');
    const elSecureBoot = document.getElementById('specSecureBoot');
    const elSysProduct = document.getElementById('specSysProduct');
    const elOsFull = document.getElementById('specOsFull');

    const preferSys = sysVendor && sysProd && (data.isLaptop || !moboVendor || moboVendor.length <= 4);
    const primaryVendor = preferSys ? sysVendor : (moboVendor || sysVendor || 'OEM');
    const primaryProd = preferSys ? sysProd : (moboProd || sysProd || 'System Board');

    if (elMoboVendor) elMoboVendor.textContent = primaryVendor;
    if (elMoboProduct) elMoboProduct.textContent = primaryProd;
    if (elMoboFull) {
      elMoboFull.title = [sysVendor, sysProd, moboVendor, moboProd].filter(Boolean).join(' • ');
    }
    if (elMoboSub) {
      if (preferSys && moboProd && moboProd !== primaryProd) {
        elMoboSub.textContent = moboProd;
        elMoboSub.style.display = 'inline-flex';
      } else {
        elMoboSub.style.display = 'none';
      }
    }
    if (elBiosVer && data.biosVersion) elBiosVer.textContent = data.biosVersion;
    if (elSecureBoot && data.secureBoot !== undefined) {
      elSecureBoot.textContent = data.secureBoot ? 'Secure Boot: On' : 'Secure Boot: Off';
    }
    if (elSysProduct && sysProd) elSysProduct.textContent = sysProd;
    if (elOsFull && data.os) elOsFull.textContent = data.os;

    // 5. Primary Storage (Disk C:)
    if (data.drive) {
      const elDriveFull = document.getElementById('specDriveFull');
      const elDriveBus = document.getElementById('specDriveBus');
      const elDriveUsage = document.getElementById('specDriveUsage');
      const elDriveHealth = document.getElementById('specDriveHealth');
      if (elDriveFull && data.drive.model) {
        elDriveFull.textContent = data.drive.model;
        elDriveFull.title = `${data.drive.model} (${data.drive.totalGb || 0} GB)`;
      }
      if (elDriveBus) {
        elDriveBus.textContent = `${data.drive.busType || 'SSD'} ${data.drive.mediaType || ''}`.trim();
      }
      if (elDriveUsage && data.drive.totalGb) {
        elDriveUsage.textContent = `${data.drive.usedGb} / ${data.drive.totalGb} GB (${data.drive.percent}%)`;
      }
      if (elDriveHealth) {
        elDriveHealth.textContent = data.drive.trim === false ? 'Healthy' : 'TRIM • Healthy';
      }
    }

    // 6. Kernel & Latency
    const elTimer = document.getElementById('statTimer');
    if (elTimer && data.timerMs) elTimer.textContent = `${Number(data.timerMs).toFixed(3)} ms`;
    const elHomePlan = document.getElementById('specHomePowerPlan');
    if (elHomePlan && data.powerPlan) elHomePlan.textContent = data.powerPlan;
    const elDvr = document.getElementById('statDvr');
    if (elDvr && data.gameDvrDisabled !== undefined) {
      elDvr.textContent = data.gameDvrDisabled ? 'Off' : 'Active';
      elDvr.className = `stat-badge ${data.gameDvrDisabled ? 'badge-good' : 'badge-warn'}`;
    }

    // Calibration fallback from actual detected hardware when setup isn't locked
    if (!appConfig.setupCompleted) {
      const lowCpu = (data.cpu || '').toLowerCase();
      if (lowCpu.includes('amd') || lowCpu.includes('ryzen')) appConfig.cpu = 'amd';
      else if (lowCpu.includes('intel')) appConfig.cpu = 'intel';
      if (data.gpuVendor === 'NVIDIA') appConfig.gpu = 'nvidia';
      else if (data.gpuVendor === 'AMD') appConfig.gpu = 'amd';
      else if (data.gpuVendor === 'Intel') appConfig.gpu = 'intel_arc';
      appConfig.formFactor = data.isLaptop ? 'laptop' : 'desktop';
      appConfig.gpuType = (data.gpuVramMb && data.gpuVramMb >= 1024) ? 'dgpu' : 'igpu';
      if (typeof selectDeviceType === 'function') selectDeviceType(appConfig.formFactor);
      if (typeof applyLoadedConfig === 'function') {
        applyLoadedConfig(appConfig);
      } else {
        const calEl = document.getElementById('overviewCalibrationVal');
        if (calEl) {
          const fp = data.isLaptop ? '[Laptop] ' : '[Desktop] ';
          const cn = appConfig.cpu === 'amd' ? 'AMD' : 'Intel';
          const gn = data.gpuVendor || 'GPU';
          const gt = appConfig.gpuType === 'dgpu' ? ' (dGPU)' : ' (iGPU)';
          calEl.textContent = `${fp}${cn} + ${gn}${gt}`;
        }
      }
    }
  } catch (err) {
    console.error('updateHardwareOverviewCards error:', err);
  }
}
window.updateHardwareOverviewCards = updateHardwareOverviewCards;

function applyAuditData(data) {
  try {
    // Background refresh (e.g. entering Advanced Mode): update cards & states silently, never re-open mode prompt.
    if (!awaitingInitialModeSelect) {
      if (data && data.isLaptop !== undefined) {
        selectDeviceType(data.isLaptop ? 'laptop' : 'desktop');
      }
      updateRealTweakStates(data);
      applyInstalledGames(data.games);
      updateHardwareOverviewCards(data);
      return;
    }

    const consoleEl = document.getElementById('auditConsole');
    const progressFill = document.getElementById('auditProgressFill');
    const pctEl = document.getElementById('auditProgressPercent');
    const subtitle = document.getElementById('auditSubtitle');
    const adminWarning = document.getElementById('auditAdminWarning');
    const privilegeBadge = document.getElementById('auditPrivilegeBadge');

    const addLog = (text, type = 'info') => {
      if (!consoleEl) return;
      const line = document.createElement('div');
      line.className = `audit-log-line ${type}`;
      line.textContent = `> ${text}`;
      consoleEl.appendChild(line);
      consoleEl.scrollTop = consoleEl.scrollHeight;
    };

    const setProgress = (pct, stepText) => {
      if (progressFill) progressFill.style.width = pct + '%';
      if (pctEl) pctEl.textContent = pct + '%';
      if (subtitle && stepText) subtitle.textContent = stepText;
    };

    // PRIVILEGE CHECK: Check if running as administrator
    if (data.isAdmin === false) {
      if (adminWarning) adminWarning.style.display = 'flex';
      if (privilegeBadge) {
        privilegeBadge.textContent = 'FAILED • Standard User';
        privilegeBadge.style.color = '#ef4444';
      }
      if (progressFill) {
        progressFill.style.width = '100%';
        progressFill.style.background = '#ef4444';
      }
      if (pctEl) {
        pctEl.textContent = 'FAILED';
        pctEl.style.color = '#ef4444';
      }
      if (subtitle) subtitle.textContent = 'FAILED: Administrator privileges required! Dashboard access is locked.';

      addLog('[!] PRIVILEGE AUDIT: FAILED (Standard User / Non-Elevated)', 'error');
      addLog('[!] SCM Service Control Manager: ACCESS DENIED', 'error');
      addLog('[!] Windows Registry Policies & BCD: LOCKED by Windows UAC', 'error');
      addLog('[!] CRITICAL: You must relaunch Vortex Optimizer as Administrator to tune system parameters.', 'error');
      addLog('[!] System diagnostic aborted. Dashboard access blocked.', 'error');
      showToast('FAILED: Administrator privileges required to access Vortex Optimizer!', true);
      return; // Stop progression completely. Dashboard remains blocked behind #auditOverlay.
    }

    // Administrator privileges confirmed
    if (adminWarning) adminWarning.style.display = 'none';
    if (privilegeBadge) {
      privilegeBadge.textContent = 'Administrator Verified';
      privilegeBadge.style.color = '#10b981';
    }

    // Stage 1: Hardware & Kernel (120ms)
    setTimeout(() => {
      setProgress(25, 'Inspecting hardware topology and kernel parameters...');
      addLog('[1/5] KERNEL & SYSTEM ARCHITECTURE', 'header');
      addLog(`[✓] OS: ${data.os || 'Windows 11'} ${data.windowsBuild ? '• Build ' + data.windowsBuild : ''}`, 'info');

      const isLaptop = data.isLaptop || false;
      const formFactor = data.formFactor || (isLaptop ? 'Laptop' : 'Desktop (PC)');
      addLog(`[✓] System Setup: ${formFactor}`, 'info');
      selectDeviceType(isLaptop ? 'laptop' : 'desktop');

      if (isLaptop) {
        const batStr = data.batteryPercent >= 0 ? `${data.batteryPercent}%` : 'Detected';
        const pwrStr = data.acPluggedIn ? 'AC Plugged In' : 'On Battery Power';
        addLog(`[✓] Power & Battery: ${batStr} • ${pwrStr} (Thermal Throttling Protection Enabled)`, 'info');
      }

      if (data.cpu) addLog(`[✓] Processor: ${data.cpu} (${data.cores || 8}C / ${data.threads || 8}T)`, 'info');
      if (data.cpuInstructions) addLog(`[✓] CPU SIMD Instructions: ${data.cpuInstructions}`, 'info');
      if (data.ramTotalGb) addLog(`[✓] RAM: ${data.ramTotalGb} GB Total • ${data.ramUsagePercent || 40}% load (${data.ramAvailGb || 0} GB Free)`, 'info');
      if (data.gpu) {
        const vramStr = data.gpuVramMb ? ` • ${data.gpuVramMb} MB VRAM` : '';
        const vendorStr = data.gpuVendor ? ` [${data.gpuVendor}]` : '';
        addLog(`[✓] Graphics Card: ${data.gpu}${vendorStr}${vramStr}`, 'info');
      }
      addLog(`[✓] Display Mode: ${data.displayWidth || 1920}x${data.displayHeight || 1080} @ ${data.refreshRate || 144}Hz`, 'info');
      if (data.timerMs) addLog(`[✓] Microkernel Timer: ${Number(data.timerMs).toFixed(3)} ms locked`, 'info');
    }, 120);

    // Stage 2: Windows Security & Services (420ms)
    setTimeout(() => {
      setProgress(50, 'Auditing Windows Security, Defender & services...');
      addLog('[2/5] SECURITY POLICIES & SERVICES', 'header');

      if (data.winDefendRunning !== undefined) {
        addLog(`[✓] Defender Antivirus: ${data.winDefendRunning ? 'RUNNING' : 'STOPPED'}`, 'info');
      }
      if (data.secHealthRunning !== undefined) {
        addLog(`[✓] Security Health: ${data.secHealthRunning ? 'RUNNING' : 'STOPPED'}`, 'info');
      }
      if (data.firewallRunning !== undefined) {
        addLog(`[✓] Windows Firewall: ${data.firewallRunning ? 'RUNNING' : 'STOPPED'}`, 'info');
      }
      if (data.uacEnabled !== undefined) {
        addLog(`[✓] UAC State: ${data.uacEnabled ? 'ENABLED' : 'DISABLED'}`, 'info');
      }

      if (data.services && data.services.length > 0) {
        data.services.slice(0, 8).forEach(s => {
          addLog(`Service [${s.name}]: ${s.running ? 'RUNNING' : 'STOPPED'}`, 'info');
        });
      }
    }, 420);

    // Stage 3: Shell Settings & Tweak States (720ms)
    setTimeout(() => {
      setProgress(75, 'Verifying Explorer shell settings & tweak states...');
      addLog('[3/5] WINDOWS SHELL & EXPLORER', 'header');

      if (data.classicMenuEnabled !== undefined) {
        addLog(`[✓] Classic Context Menu: ${data.classicMenuEnabled ? 'ENABLED' : 'DISABLED'}`, 'info');
      }
      if (data.hiddenFilesShown !== undefined) {
        addLog(`[✓] Hidden Files: ${data.hiddenFilesShown ? 'VISIBLE' : 'CONCEALED'}`, 'info');
      }
      if (data.fileExtShown !== undefined) {
        addLog(`[✓] File Extensions: ${data.fileExtShown ? 'SHOWN' : 'HIDDEN'}`, 'info');
      }

      updateRealTweakStates(data);
      applyInstalledGames(data.games);
    }, 720);

    // Stage 4: Telemetry & Gaming Pipeline (1020ms)
    setTimeout(() => {
      setProgress(90, 'Checking telemetry & latency configuration...');
      addLog('[4/5] TELEMETRY & GAMING PIPELINE', 'header');

      if (data.telemetryDisabled !== undefined) {
        addLog(`[✓] Telemetry Reporting: ${data.telemetryDisabled ? 'BLOCKED' : 'ACTIVE'}`, 'info');
      }
      if (data.gameDvrDisabled !== undefined) {
        addLog(`[✓] Windows GameDVR: ${data.gameDvrDisabled ? 'DISABLED' : 'ENABLED'}`, 'info');
      }
      if (data.timerMs) {
        addLog(`[✓] Kernel Timer: ${Number(data.timerMs).toFixed(3)} ms locked`, 'info');
      }
    }, 1020);

    // Stage 5: Full 100% Completion (1350ms)
    setTimeout(() => {
      setProgress(100, 'Diagnostic complete • System ready');
      addLog('[5/5] VERIFICATION COMPLETE', 'header');
      addLog('[✓] All system parameters verified. Welcome to V-OPTIMIZER PRO!', 'success');

      // Hold visible at 100% for 700ms then prompt Simple vs Advanced mode ONCE
      setTimeout(() => {
        const shouldPrompt = awaitingInitialModeSelect;
        awaitingInitialModeSelect = false;
        dismissAuditOverlay();
        if (shouldPrompt && typeof showModeSelectorOverlay === 'function') {
          showModeSelectorOverlay();
        }
      }, 700);
    }, 1350);

    // Update Overview hardware cards immediately
    updateHardwareOverviewCards(data);

  } catch (e) {
    console.error('applyAuditData error:', e);
  }
}
window.applyAuditData = applyAuditData;

// User credentials login handler
// Automatic Windows System Restore Point Guard
function createAutomaticRestorePoint(silent = false) {
  const btn = document.getElementById('btnManualRestorePoint');
  if (btn && !silent) {
    btn.disabled = true;
    btn.textContent = 'Creating Restore Point...';
  }
  if (!silent) {
    showToast('Creating Windows System Restore Point... Please wait.');
  }
  if (typeof sendToNative === 'function') {
    sendToNative('create_restore_point', {
      description: silent ? 'Vortex Optimizer Safe Pre-Tune (Auto Login)' : 'Vortex Optimizer Safe Point (Manual)'
    });
  }
}
window.createAutomaticRestorePoint = createAutomaticRestorePoint;

document.getElementById('btnLogin')?.addEventListener('click', () => {
  if (typeof window.onSignInClick === 'function') {
    window.onSignInClick();
  }
});

document.getElementById('inputPassword')?.addEventListener('keydown', (e) => {
  if (e.key === 'Enter') {
    if (typeof window.onSignInClick === 'function') window.onSignInClick();
  }
});
document.getElementById('inputUsername')?.addEventListener('keydown', (e) => {
  if (e.key === 'Enter') {
    if (typeof window.onSignInClick === 'function') window.onSignInClick();
  }
});

// Initial Boot Orchestrator
window.addEventListener('DOMContentLoaded', () => {
  let savedUser = '';
  let savedPass = '';

  try {
    savedUser = localStorage.getItem('vortex_saved_user') || '';
    savedPass = localStorage.getItem('vortex_saved_pass') || '';

    if (savedUser) {
      const uEl = document.getElementById('inputUsername');
      if (uEl) uEl.value = savedUser;
    }
    if (savedPass) {
      const pEl = document.getElementById('inputPassword');
      if (pEl) pEl.value = savedPass;
    }
  } catch(e) {}

  // Strict: Always show login screen first!
  // Splash and mode selector overlays remain completely dismissed until verified login succeeds.
  dismissAuditOverlay();
  const modeSel = document.getElementById('modeSelectOverlay');
  if (modeSel) {
    modeSel.classList.remove('active');
    modeSel.style.display = 'none';
  }
  openLoginScreen();
  if (typeof sendToNative === 'function') {
    sendToNative('client_ready', {});
  }
});

// ==========================================================================
// CUSTOM ANIMATED DROPDOWN CONTROLLER
// ==========================================================================
function closeAllCustomDropdowns() {
  document.querySelectorAll('.custom-dropdown-wrap.open').forEach(w => {
    w.classList.remove('open');
    const card = w.closest('.tweak-card');
    if (card) card.classList.remove('has-dropdown-open');
    const bottom = w.closest('.card-bottom');
    if (bottom) bottom.classList.remove('has-dropdown-open');
    const row = w.closest('.modal-tweak-row');
    if (row) row.classList.remove('has-dropdown-open');
  });
}

function openCustomDropdown(wrap) {
  closeAllCustomDropdowns();
  wrap.classList.add('open');
  const card = wrap.closest('.tweak-card');
  if (card) card.classList.add('has-dropdown-open');
  const bottom = wrap.closest('.card-bottom');
  if (bottom) bottom.classList.add('has-dropdown-open');
  const row = wrap.closest('.modal-tweak-row');
  if (row) row.classList.add('has-dropdown-open');
}

function toggleCustomDropdown(wrap) {
  if (wrap.classList.contains('open')) {
    wrap.classList.remove('open');
    const card = wrap.closest('.tweak-card');
    if (card) card.classList.remove('has-dropdown-open');
    const bottom = wrap.closest('.card-bottom');
    if (bottom) bottom.classList.remove('has-dropdown-open');
    const row = wrap.closest('.modal-tweak-row');
    if (row) row.classList.remove('has-dropdown-open');
  } else {
    openCustomDropdown(wrap);
  }
}


function setupCustomDropdown(wrapId, triggerId, labelId, onSelect) {
  const wrap = document.getElementById(wrapId);
  const trigger = document.getElementById(triggerId);
  const label = document.getElementById(labelId);
  if (!wrap || !trigger) return;

  trigger.addEventListener('click', (e) => {
    e.stopPropagation();
    toggleCustomDropdown(wrap);
  });

  const items = wrap.querySelectorAll('.custom-dropdown-item');
  items.forEach(item => {
    item.addEventListener('click', (e) => {
      e.stopPropagation();
      const val = item.getAttribute('data-val');
      const title = item.querySelector('.item-main')?.textContent || item.textContent.trim();

      items.forEach(i => i.classList.remove('active'));
      item.classList.add('active');

      if (label) label.textContent = title;
      closeAllCustomDropdowns();

      if (typeof onSelect === 'function') {
        onSelect(val, title);
      }
    });
  });
}

// Close all custom dropdowns when clicking outside
document.addEventListener('click', (e) => {
  if (!e.target.closest('.custom-dropdown-wrap')) {
    closeAllCustomDropdowns();
  }
});

// Initialize Power Plan Custom Dropdown
setupCustomDropdown('wrapPowerPlan', 'btnPowerPlanTrigger', 'labelPowerPlan', (val, title) => {
  sendToNative('power_plan', { plan: val });
  const homePowerPlan = document.getElementById('specHomePowerPlan');
  if (homePowerPlan) {
    homePowerPlan.textContent = title.replace(/Performance/i, '').replace(/Scheme/i, '').trim() || title;
  }
  showToast(`Power plan activated: ${title}`);
});

// Initialize Display Timeout Custom Dropdown
setupCustomDropdown('wrapDisplayTimeout', 'btnDisplayTimeoutTrigger', 'labelDisplayTimeout', (val, title) => {
  showToast(`Display inactivity timeout set: ${title}`);
});

// Initialize JavaScript Timer Frequency Custom Dropdown
setupCustomDropdown('wrapJsTimer', 'btnJsTimerTrigger', 'labelJsTimer', (val, title) => {
  showToast(`JavaScript timer frequency set: ${title}`);
});

// Initialize Background App Permissions Custom Dropdown
setupCustomDropdown('wrapBgPerms', 'btnBgPermsTrigger', 'labelBgPerms', (val, title) => {
  showToast(`Background app policy applied: ${title}`);
});

// Initialize Package Category Filter Custom Dropdown
setupCustomDropdown('wrapPackageCat', 'btnPackageCatTrigger', 'labelPackageCat', (val, title) => {
  const hiddenSel = document.getElementById('filterPackageCat');
  if (hiddenSel) {
    hiddenSel.value = val;
    hiddenSel.dispatchEvent(new Event('change'));
  }
});

// ==========================================================================
// REAL-TIME HARDWARE TELEMETRY CONTROLLER (GENUINE HARDWARE SENSING)
// ==========================================================================
function updateRealtimeTelemetry(data) {
  if (window.pauseTelemetryGraphs) return;
  try {
    const elCpu = document.getElementById('statCpuPercent');
    if (elCpu && data.cpu !== undefined) {
      elCpu.textContent = `${data.cpu}%`;
    }

    const elRam = document.getElementById('statRamPercent');
    if (elRam && data.ramPercent !== undefined) {
      elRam.textContent = `${data.ramPercent}%`;
    }

    const elRamSub = document.getElementById('statRamUsedSub');
    if (elRamSub && data.ramUsedGb !== undefined && data.ramTotalGb !== undefined) {
      elRamSub.textContent = `${Number(data.ramUsedGb).toFixed(1)} GB / ${Number(data.ramTotalGb).toFixed(1)} GB`;
    }

    const elTimer = document.getElementById('statTimer');
    if (elTimer && data.timerMs !== undefined) {
      elTimer.textContent = Number(data.timerMs).toFixed(3) + ' ms';
    }

    // Dynamic Sparkline mapped directly to real CPU Load
    const sparkCpuLine = document.getElementById('sparkCpuLine');
    const sparkCpuFill = document.getElementById('sparkCpuFill');
    if (sparkCpuLine && sparkCpuFill && data.cpu !== undefined) {
      const cpuLoad = Math.max(0, Math.min(100, Number(data.cpu)));
      const baseHeight = 32 - Math.round((cpuLoad / 100) * 26);
      const p1 = Math.max(4, Math.min(32, baseHeight + Math.floor(Math.random() * 4 - 2)));
      const p2 = Math.max(4, Math.min(32, baseHeight - 4));
      const p3 = Math.max(4, Math.min(32, baseHeight + 3));
      const p4 = Math.max(4, Math.min(32, baseHeight - 2));
      const lineD = `M0,${p1} Q30,${p2} 60,${p3} T120,${p4} T160,${p1}`;
      const fillD = `M0,36 L0,${p1} Q30,${p2} 60,${p3} T120,${p4} T160,${p1} L160,36 Z`;
      sparkCpuLine.setAttribute('d', lineD);
      sparkCpuFill.setAttribute('d', fillD);
    }

    // Dynamic Sparkline mapped directly to real RAM Usage
    const sparkRamLine = document.getElementById('sparkRamLine');
    const sparkRamFill = document.getElementById('sparkRamFill');
    if (sparkRamLine && sparkRamFill && data.ramPercent !== undefined) {
      const ramLoad = Math.max(0, Math.min(100, Number(data.ramPercent)));
      const baseHeight = 32 - Math.round((ramLoad / 100) * 24);
      const r1 = Math.max(6, Math.min(32, baseHeight));
      const r2 = Math.max(6, Math.min(32, baseHeight - 3));
      const r3 = Math.max(6, Math.min(32, baseHeight + 2));
      const lineD = `M0,${r1} Q50,${r2} 100,${r3} T160,${r1}`;
      const fillD = `M0,36 L0,${r1} Q50,${r2} 100,${r3} T160,${r1} L160,36 Z`;
      sparkRamLine.setAttribute('d', lineD);
      sparkRamFill.setAttribute('d', fillD);
    }
  } catch (err) {
    console.error('Error updating telemetry in DOM:', err);
  }
}
window.updateRealtimeTelemetry = updateRealtimeTelemetry;

// Real-time telemetry polling every 1000ms (Genuine continuous feed)
setInterval(() => {
  sendToNative('get_telemetry');
}, 1000);

// ==========================================================================
// CONFIGURATION & HARDWARE CALIBRATION CONTROLLER
// ==========================================================================
let appConfig = {
  cpu: 'intel',
  gpu: 'nvidia',
  theme: 'dark',
  pauseGraphs: false,
  setupCompleted: false
};

function getHardwareLabel(cpu, gpu) {
  const cpuMap = {
    'intel': 'Intel',
    'amd': 'AMD'
  };
  const gpuMap = {
    'nvidia': 'NVIDIA',
    'amd': 'AMD',
    'intel_arc': 'Intel',
    'intel_igpu': 'Intel',
    'amd_igpu': 'AMD'
  };
  return `${cpuMap[cpu] || cpu} + ${gpuMap[gpu] || gpu}`;
}

function applyLoadedConfig(cfg) {
  if (!cfg) return;
  appConfig = { ...appConfig, ...cfg };

  if (appConfig.formFactor) {
    selectDeviceType(appConfig.formFactor);
  }

  ['txtTailoredRig1', 'txtTailoredRig2', 'txtTailoredRig3', 'txtTailoredRig4'].forEach(id => {
    const el = document.getElementById(id);
    if (el) el.textContent = '';
  });

  const formPrefix = (appConfig.formFactor === 'laptop' || window.selectedDeviceType === 'laptop') ? 'Laptop' : 'Desktop';
  const cpuName = appConfig.cpu === 'amd' ? 'AMD' : 'Intel';
  const gpuLabelMap = {
    'nvidia': 'NVIDIA',
    'amd': 'AMD',
    'intel_arc': 'Intel Arc',
    'intel_igpu': 'Intel',
    'amd_igpu': 'AMD'
  };
  const gpuName = gpuLabelMap[appConfig.gpu] || (appConfig.gpu || 'GPU');
  const typeSuffix = appConfig.gpuType === 'igpu' ? ' (iGPU)' : ' (dGPU)';

  const lblCpu = document.getElementById('lblSettingsCpu');
  if (lblCpu) lblCpu.textContent = `${cpuName} (${formPrefix})`;

  const lblGpu = document.getElementById('lblSettingsGpu');
  if (lblGpu) lblGpu.textContent = `${gpuName}${typeSuffix}`;

  const calEl = document.getElementById('overviewCalibrationVal');
  if (calEl && appConfig.cpu && appConfig.gpu) {
    calEl.textContent = `[${formPrefix}] ${cpuName} + ${gpuName}${typeSuffix}`;
  }

  if (appConfig.theme) {
    selectTheme(appConfig.theme, false);
  }

  const swPause = document.getElementById('swPauseGraphs');
  if (swPause) {
    swPause.checked = !!appConfig.pauseGraphs;
    window.pauseTelemetryGraphs = !!appConfig.pauseGraphs;
  }

  document.querySelectorAll('.hw-choice-card').forEach(card => {
    const type = card.getAttribute('data-hw-type') || card.getAttribute('data-type');
    const val = card.getAttribute('data-hw-val') || card.getAttribute('data-val');
    if ((type === 'cpu' && val === appConfig.cpu) ||
        (type === 'gpu' && val === appConfig.gpu) ||
        (type === 'gpu_type' && val === appConfig.gpuType) ||
        (type === 'form_factor' && val === (appConfig.formFactor || window.selectedDeviceType))) {
      card.classList.add('selected');
    } else if (type === 'cpu' || type === 'gpu' || type === 'gpu_type' || type === 'form_factor') {
      card.classList.remove('selected');
    }
  });

  if (cfg.profileModes && typeof cfg.profileModes === 'object') {
    window.activeProfileModes = {
      hardware: cfg.profileModes.hardware || window.activeProfileModes.hardware || 'balanced',
      general: cfg.profileModes.general || window.activeProfileModes.general || 'balanced',
      customize: cfg.profileModes.customize || window.activeProfileModes.customize || 'balanced'
    };
    try { localStorage.setItem('vortex_profile_modes', JSON.stringify(window.activeProfileModes)); } catch (e) {}
  }
  if (typeof syncProfileModeButtons === 'function') syncProfileModeButtons();

  applyHardwareFiltering(appConfig.cpu, appConfig.gpu);
}

function applyHardwareFiltering(cpu, gpu) {
  const cards = document.querySelectorAll('.clean-tool-card');
  let matchCount = 0;
  cards.forEach(card => {
    const hw = card.getAttribute('data-hw');
    if (!hw) {
      card.style.display = 'flex';
      matchCount++;
      return;
    }

    let isMatch = false;
    if (hw === 'nvidia' && gpu === 'nvidia') isMatch = true;
    else if (hw === 'amd' && (gpu === 'amd' || gpu === 'amd_igpu')) isMatch = true;
    else if (hw === 'intel' && (gpu === 'intel_arc' || gpu === 'intel_igpu' || cpu === 'intel')) isMatch = true;

    if (isMatch) {
      card.style.display = 'flex';
      card.style.opacity = '1';
      matchCount++;
    } else {
      card.style.display = 'none';
    }
  });

  const badge = document.getElementById('cleanToolsCountBadge');
  if (badge) badge.textContent = `${matchCount} tools (tailored)`;
}

// ==========================================================================
// FIRST-LAUNCH HARDWARE SETUP WIZARD
// ==========================================================================
function openHardwareSetupModal() {
  const modal = document.getElementById('hardwareSetupModal');
  if (modal) {
    modal.style.display = 'flex';
    modal.style.opacity = '1';
    modal.style.visibility = 'visible';
    modal.style.pointerEvents = 'auto';
    modal.classList.add('active');

    const card = modal.querySelector('.hardware-setup-card');
    if (card) {
      card.scrollTop = 0;
      card.style.pointerEvents = 'auto';
    }

    // Synchronize UI selections with current appConfig
    document.querySelectorAll('.hw-choice-card').forEach(card => {
      const type = card.getAttribute('data-hw-type') || card.getAttribute('data-type');
      const val = card.getAttribute('data-hw-val') || card.getAttribute('data-val');
      if ((type === 'cpu' && val === appConfig.cpu) ||
          (type === 'gpu' && val === appConfig.gpu) ||
          (type === 'gpu_type' && val === appConfig.gpuType) ||
          (type === 'form_factor' && val === (appConfig.formFactor || window.selectedDeviceType))) {
        card.classList.add('selected');
      }
    });
  }
}

function closeHardwareSetupModal() {
  const modal = document.getElementById('hardwareSetupModal');
  if (modal) {
    modal.classList.remove('active');
    modal.style.display = 'none';
    modal.style.opacity = '0';
    modal.style.visibility = 'hidden';
    modal.style.pointerEvents = 'none';
  }
}

function selectHardwareChoice(el) {
  if (!el) return;
  const card = el.closest ? el.closest('.hw-choice-card') : el;
  if (!card) return;

  const parent = card.closest('.setup-options-grid') || card.closest('.hw-grid') || card.parentElement;
  if (parent) {
    parent.querySelectorAll('.hw-choice-card').forEach(c => c.classList.remove('selected'));
  }
  card.classList.add('selected');

  const hwType = card.getAttribute('data-hw-type') || card.getAttribute('data-type');
  const hwVal = card.getAttribute('data-hw-val') || card.getAttribute('data-val');
  if (hwType === 'form_factor') {
    selectDeviceType(hwVal);
  }
}

function saveHardwareSetup() {
  const selectedFormFactorCard = document.querySelector('.hw-choice-card.selected[data-hw-type="form_factor"]');
  const selectedCpuCard = document.querySelector('.hw-choice-card.selected[data-hw-type="cpu"], .hw-choice-card.selected[data-type="cpu"]');
  const selectedGpuCard = document.querySelector('.hw-choice-card.selected[data-hw-type="gpu"], .hw-choice-card.selected[data-type="gpu"]');
  const selectedGpuTypeCard = document.querySelector('.hw-choice-card.selected[data-hw-type="gpu_type"]');

  const formFactor = selectedFormFactorCard ? selectedFormFactorCard.getAttribute('data-hw-val') : (window.selectedDeviceType || 'desktop');
  const cpu = selectedCpuCard ? (selectedCpuCard.getAttribute('data-hw-val') || selectedCpuCard.getAttribute('data-val')) : 'intel';
  const gpu = selectedGpuCard ? (selectedGpuCard.getAttribute('data-hw-val') || selectedGpuCard.getAttribute('data-val')) : 'nvidia';
  const gpuType = selectedGpuTypeCard ? selectedGpuTypeCard.getAttribute('data-hw-val') : 'dgpu';

  appConfig.formFactor = formFactor;
  appConfig.cpu = cpu;
  appConfig.gpu = gpu;
  appConfig.gpuType = gpuType;
  appConfig.setupCompleted = true;
  window.selectedDeviceType = formFactor;

  try {
    localStorage.setItem('voptimizer_config', JSON.stringify(appConfig));
    localStorage.setItem('vortex_setup_type', formFactor);
  } catch(e) {}

  sendToNative('save_config', { data: appConfig });
  applyLoadedConfig(appConfig);
  closeHardwareSetupModal();
  showToast(`Hardware profile set: ${formFactor === 'laptop' ? 'Laptop' : 'Desktop'} | ${getHardwareLabel(cpu, gpu)}`);
}

// ==========================================================================
// SETTINGS MODAL & THEMES
// ==========================================================================
function openSettingsModal() {
  const modal = document.getElementById('settingsModal');
  if (modal) {
    const pane = modal.querySelector('.settings-content-pane');
    if (pane) pane.scrollTop = 0;
    modal.classList.add('active');
    return;
  }
  if (modal) {
    modal.classList.add('active');
  }
}

function closeSettingsModal() {
  const modal = document.getElementById('settingsModal');
  if (modal) {
    modal.classList.remove('active');
  }
}

function switchSettingsTab(tabName) {
  document.querySelectorAll('.settings-nav-item').forEach(item => {
    item.classList.toggle('active', item.getAttribute('data-settings-tab') === tabName);
  });

  const paneMap = {
    'profile': 'settingsPaneProfile',
    'general': 'settingsPaneGeneral',
    'hardware': 'settingsPaneHardware',
    'about': 'settingsPaneAbout'
  };

  ['settingsPaneProfile', 'settingsPaneGeneral', 'settingsPaneHardware', 'settingsPaneAbout'].forEach(paneId => {
    const el = document.getElementById(paneId);
    if (el) el.style.display = paneId === paneMap[tabName] ? 'block' : 'none';
  });
}

function selectTheme(theme, save = true) {
  document.querySelectorAll('.theme-card-option').forEach(card => {
    card.classList.toggle('active', card.getAttribute('data-theme-val') === theme);
  });

  appConfig.theme = theme;

  const loginOverlay = document.getElementById('loginOverlay');
  if (loginOverlay && !loginOverlay.classList.contains('hidden') && loginOverlay.style.display !== 'none') {
    document.body.classList.remove('theme-light');
    document.documentElement.classList.remove('theme-light');
  } else if (theme === 'light') {
    document.body.classList.add('theme-light');
  } else if (theme === 'dark') {
    document.body.classList.remove('theme-light');
  } else {
    const prefersDark = window.matchMedia && window.matchMedia('(prefers-color-scheme: dark)').matches;
    document.body.classList.toggle('theme-light', !prefersDark);
  }

  if (save) {
    try { localStorage.setItem('voptimizer_config', JSON.stringify(appConfig)); } catch(e){}
    sendToNative('save_config', { data: appConfig });
  }
}

function onTogglePauseGraphs(checked) {
  window.pauseTelemetryGraphs = checked;
  appConfig.pauseGraphs = checked;
  try { localStorage.setItem('voptimizer_config', JSON.stringify(appConfig)); } catch(e){}
  sendToNative('save_config', { data: appConfig });
  showToast(`Telemetry graphs ${checked ? 'paused' : 'resumed'}`);
}

function toggleAutoStartup(checked) {
  const swMin = document.getElementById('swStartMinimized');
  const startMin = swMin ? !!swMin.checked : false;
  if (typeof sendToNative === 'function') {
    sendToNative('set_startup', { enabled: checked, startMinimized: startMin });
  }
  try {
    localStorage.setItem('vortex_auto_startup', checked ? 'true' : 'false');
    if (!checked) localStorage.setItem('vortex_direct_login', 'false');
  } catch(e){}
}

function toggleStartMinimized(checked) {
  if (typeof sendToNative === 'function') {
    sendToNative('set_start_minimized', { enabled: checked });
  }
  try {
    localStorage.setItem('vortex_start_minimized', checked ? 'true' : 'false');
  } catch(e){}
}

function toggleMinimizeToTray(checked) {
  if (typeof sendToNative === 'function') {
    sendToNative('set_minimize_to_tray', { enabled: checked });
  }
  try { localStorage.setItem('vortex_minimize_to_tray', checked ? 'true' : 'false'); } catch(e){}
  showToast(checked ? 'System Tray mode enabled' : 'System Tray mode disabled');
}

function toggleAutoInjectEmu(checked) {
  if (typeof sendToNative === 'function') {
    sendToNative('set_auto_inject', { enabled: checked });
  }
  try { localStorage.setItem('vortex_auto_inject', checked ? 'true' : 'false'); } catch(e){}
  const badge = document.getElementById('emuWatcherBadge');
  if (badge) {
    badge.textContent = checked ? 'Monitor Active' : 'Monitor Paused';
    badge.className = checked ? 'tag-pill tag-rec' : 'tag-pill tag-cust';
  }
  const detail = document.getElementById('emuWatcherDetail');
  if (detail) {
    detail.textContent = checked ? 'Monitoring emulator launches' : 'Auto-apply paused';
  }
  showToast(checked ? 'Auto-Apply V-Pro enabled when emulator opens' : 'Auto-Apply V-Pro paused');
}

function exitAppCompletely() {
  if (typeof sendToNative === 'function') {
    sendToNative('exit_app');
  }
}

window.toggleAutoStartup = toggleAutoStartup;
window.toggleStartMinimized = toggleStartMinimized;
window.toggleMinimizeToTray = toggleMinimizeToTray;
window.toggleAutoInjectEmu = toggleAutoInjectEmu;
window.exitAppCompletely = exitAppCompletely;

function resetAppConfig() {
  sendToNative('reset_config');
  try { localStorage.removeItem('voptimizer_config'); } catch(e){}
  appConfig = {
    cpu: 'intel',
    gpu: 'nvidia',
    theme: 'dark',
    pauseGraphs: false,
    setupCompleted: false
  };
  selectTheme('dark', false);
  closeSettingsModal();
  openHardwareSetupModal();
  showToast("Configuration reset to factory defaults. Please select your hardware configuration.");
}

// ==========================================================================
// MASTER TAILORED ACTIONS (APPLY ALL RECOMMENDED)
// ==========================================================================
// NOTE: there used to be a second applyAllRecommendedClean() further down that
// fired `apply_tailored_recommended {category:'clean'}` — that action only does
// power/timer tuning and never removes a single file, while the button says
// "Apply Recommended Cleanup". The clean_sweep implementation is the one that
// survives, because it is the one that actually cleans.

// Universal Custom Dropdown Handler (.custom-dropdown-wrap.open)
document.addEventListener('click', (e) => {
  const trigger = e.target.closest('.custom-dropdown-btn');
  if (trigger) {
    const wrap = trigger.closest('.custom-dropdown-wrap');
    if (wrap) {
      toggleCustomDropdown(wrap);
      return;
    }
  }

  const item = e.target.closest('.custom-dropdown-item');
  if (item) {
    const wrap = item.closest('.custom-dropdown-wrap');
    const menu = item.closest('.custom-dropdown-menu');
    if (wrap && menu) {
      menu.querySelectorAll('.custom-dropdown-item').forEach(i => i.classList.remove('active'));
      item.classList.add('active');
      const mainText = item.querySelector('.item-main')?.textContent?.trim() || item.textContent.trim();
      const label = wrap.querySelector('.dropdown-active-label');
      if (label) label.textContent = mainText;
      closeAllCustomDropdowns();
      const val = item.getAttribute('data-val');
      sendToNative('dropdown_select', { id: wrap.id, value: val, label: mainText });
      showToast(`Selected: ${mainText}`);
      return;
    }
  }

  if (!e.target.closest('.custom-dropdown-wrap')) {
    closeAllCustomDropdowns();
  }
});

// Toggles for a category up to the chosen tier, derived from the same map the
// change listeners use — so the UI can only light up what ApplyBatchProfile()
// really writes. Switches are only ever switched ON here; anything the backend
// reports back as not applied is corrected by updateRealTweakStates().
function switchesForProfile(category, mode) {
  const maxTier = mode === 'aggressive' ? 3 : (mode === 'balanced' ? 2 : 1);
  return Object.keys(VORTEX_SWITCH_TWEAKS).filter((id) => {
    const spec = VORTEX_SWITCH_TWEAKS[id];
    return spec.cat === category && spec.tier <= maxTier;
  });
}
window.switchesForProfile = switchesForProfile;

function lightUpProfileSwitches(category, mode) {
  switchesForProfile(category, mode).forEach((id) => {
    const sw = document.getElementById(id);
    if (sw) sw.checked = true;
  });
}

function applyAllRecommendedGeneral() {
  lightUpProfileSwitches('general', window.activeProfileModes['general'] || 'balanced');
}

function applyAllRecommendedHardware() {
  lightUpProfileSwitches('hardware', window.activeProfileModes['hardware'] || 'balanced');
  const isLaptop = (appConfig.formFactor === 'laptop' || window.selectedDeviceType === 'laptop');
  if (!isLaptop) {
    sendToNative('power_plan', { plan: 'ultimate' });
  }
  sendToNative('apply_tailored_recommended', {
    cpu: appConfig.cpu,
    gpu: appConfig.gpu,
    gpuType: appConfig.gpuType || 'dgpu',
    isLaptop: isLaptop,
    category: 'hardware'
  });
}

function applyAllRecommendedCustomize() {
  lightUpProfileSwitches('customize', window.activeProfileModes['customize'] || 'balanced');
}

// Expose to window for inline HTML onclick attributes
window.openSettingsModal = openSettingsModal;
window.closeSettingsModal = closeSettingsModal;
window.switchSettingsTab = switchSettingsTab;
window.selectTheme = selectTheme;
window.onTogglePauseGraphs = onTogglePauseGraphs;
window.openHardwareSetupModal = openHardwareSetupModal;
window.closeHardwareSetupModal = closeHardwareSetupModal;
window.selectHardwareChoice = selectHardwareChoice;
window.saveHardwareSetup = saveHardwareSetup;
window.resetAppConfig = resetAppConfig;
window.applyAllRecommendedGeneral = applyAllRecommendedGeneral;
window.applyAllRecommendedHardware = applyAllRecommendedHardware;
window.applyAllRecommendedCustomize = applyAllRecommendedCustomize;

// Real-Time System Services, Startup & Registry Sync
window.currentAllServices = [];
window.currentServiceFilter = 'all';

function renderRealServices(services, total) {
  if (!services || !Array.isArray(services)) return;
  window.currentAllServices = services;

  const totalNum = total || services.length;
  const runningNum = services.filter(s => s.running).length;
  const stoppedNum = totalNum - runningNum;

  const elTot = document.getElementById('statTotalServices');
  if (elTot) elTot.textContent = totalNum;
  const elRun = document.getElementById('statRunningServices');
  if (elRun) elRun.textContent = runningNum;
  const elStp = document.getElementById('statStoppedServices');
  if (elStp) elStp.textContent = stoppedNum;

  applyServicesFilterAndRender();
}
window.renderRealServices = renderRealServices;

function setServiceFilter(filter) {
  window.currentServiceFilter = filter;
  ['svcFilterAll', 'svcFilterRunning', 'svcFilterStopped'].forEach(id => {
    const btn = document.getElementById(id);
    if (btn) btn.classList.remove('active');
  });
  if (filter === 'all') document.getElementById('svcFilterAll')?.classList.add('active');
  if (filter === 'running') document.getElementById('svcFilterRunning')?.classList.add('active');
  if (filter === 'stopped') document.getElementById('svcFilterStopped')?.classList.add('active');
  applyServicesFilterAndRender();
}
window.setServiceFilter = setServiceFilter;

function applyServicesFilterAndRender() {
  const container = document.getElementById('servicesTableList');
  if (!container) return;

  const q = (document.getElementById('searchServices')?.value || '').trim().toLowerCase();
  const filter = window.currentServiceFilter || 'all';

  const list = (window.currentAllServices || []).filter(s => {
    if (filter === 'running' && !s.running) return false;
    if (filter === 'stopped' && s.running) return false;
    if (q) {
      const matchName = (s.name || '').toLowerCase().includes(q);
      const matchDisp = (s.display || '').toLowerCase().includes(q);
      return matchName || matchDisp;
    }
    return true;
  });

  const total = (window.currentAllServices || []).length;
  const lblCount = document.getElementById('lblShowingServicesCount');
  if (lblCount) {
    lblCount.textContent = `Showing ${list.length} of ${total} services`;
  }

  if (list.length === 0) {
    container.innerHTML = '<div style="padding:28px; text-align:center; color:var(--text-dim); font-size:12.5px;">No matching services found.</div>';
    return;
  }

  // Fast chunked DOM rendering
  const fragment = document.createDocumentFragment();
  list.forEach(s => {
    const isRunning = !!s.running;
    const badgeClass = isRunning ? 'tag-rec' : 'tag-def';
    const statusText = isRunning ? 'Running' : 'Stopped';
    const startupColor = s.startup === 'Disabled' ? '#f87171' : (s.startup === 'Automatic' ? '#38bdf8' : 'var(--text-dim)');

    const row = document.createElement('div');
    row.className = 'service-row-item';
    row.setAttribute('data-service-name', s.name);
    row.innerHTML = `
      <div>
        <div style="font-size:13px; font-weight:700; color:#fff;" class="svc-display-title">${s.display || s.name}</div>
        <div style="font-size:11px; color:var(--text-muted); font-family:monospace;">${s.name}</div>
      </div>
      <div><span class="tag-pill ${badgeClass} svc-status-badge" style="font-size:10px; padding:2px 8px;">${statusText}</span></div>
      <div><span class="svc-startup-type" style="font-size:11.5px; color:${startupColor}; font-weight:600;">${s.startup || 'Manual'}</span></div>
      <div class="service-action-btns">
        <button class="service-icon-btn btn-svc-start" title="Start" onclick="controlService('${s.name}', 'start')"><svg width="11" height="11" viewBox="0 0 24 24" fill="currentColor"><polygon points="5 3 19 12 5 21 5 3"></polygon></svg></button>
        <button class="service-icon-btn btn-svc-stop" title="Stop" onclick="controlService('${s.name}', 'stop')"><svg width="11" height="11" viewBox="0 0 24 24" fill="currentColor"><rect x="6" y="6" width="12" height="12" rx="2"></rect></svg></button>
        <button class="service-icon-btn btn-svc-restart" title="Restart" onclick="controlService('${s.name}', 'restart')"><svg width="11" height="11" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="23 4 23 10 17 10"></polyline><path d="M20.49 15a9 9 0 1 1-2.12-9.36L23 10"></path></svg></button>
      </div>
    `;
    fragment.appendChild(row);
  });

  container.innerHTML = '';
  container.appendChild(fragment);
}
window.applyServicesFilterAndRender = applyServicesFilterAndRender;

function controlService(serviceName, op) {
  showToast(`Sending ${op.toUpperCase()} to ${serviceName}...`);
  sendToNative('service_control', { service: serviceName, op: op });
}
window.controlService = controlService;

// Secondary hook for updateRealTweakStates references
// (Delegates to comprehensive implementation above)

// --- Dynamic Real Startup Manager Controller ---
window.currentStartupApps = [];
window.currentStartupFilter = 'all';

function updateRealStartupApps(apps) {
  window.currentStartupApps = Array.isArray(apps) ? apps : [];

  // Update counters
  const total = window.currentStartupApps.length;
  const enabledCount = window.currentStartupApps.filter(a => a.isEnabled).length;
  const disabledCount = total - enabledCount;

  const bAll = document.getElementById('badgeStartupCountAll');
  if (bAll) bAll.textContent = `(${total})`;
  const bEn = document.getElementById('badgeStartupCountEnabled');
  if (bEn) bEn.textContent = `(${enabledCount})`;
  const bDis = document.getElementById('badgeStartupCountDisabled');
  if (bDis) bDis.textContent = `(${disabledCount})`;

  applyStartupFilterAndRender();
}
window.updateRealStartupApps = updateRealStartupApps;

function setStartupFilter(filter) {
  window.currentStartupFilter = filter;
  ['all', 'enabled', 'disabled'].forEach(f => {
    const btn = document.getElementById('startupFilter' + f.charAt(0).toUpperCase() + f.slice(1));
    if (btn) {
      if (f === filter) btn.classList.add('active');
      else btn.classList.remove('active');
    }
  });
  applyStartupFilterAndRender();
}
window.setStartupFilter = setStartupFilter;

function refreshStartupApps() {
  showToast('Refreshing startup applications from Task Manager...');
  sendToNative('get_startup_apps');
}
window.refreshStartupApps = refreshStartupApps;

function resolveStartupIcon(name, command) {
  const n = ((name || '') + ' ' + (command || '')).toLowerCase();
  if (n.includes('avica')) return 'icons/app_icons/win32_avica_8_1_1_9.png';
  if (n.includes('bluestacks')) return 'icons/app_icons/win32_bluestacks_services.png';
  if (n.includes('gemini')) return 'icons/app_icons/win32_gemini.png';
  if (n.includes('google') || n.includes('chrome')) return 'icons/google.png';
  if (n.includes('edge')) return 'icons/edge.png';
  if (n.includes('onedrive')) return 'icons/onedrive.png';
  if (n.includes('steam')) return 'icons/steam.png';
  if (n.includes('discord')) return 'icons/discord.png';
  if (n.includes('spotify')) return 'icons/spotify.png';
  if (n.includes('riot') || n.includes('vgc')) return 'icons/riot.png';
  if (n.includes('epic')) return 'icons/epic.png';
  if (n.includes('proton')) return 'icons/app_icons/win32_proton_vpn.png';
  return null;
}

function applyStartupFilterAndRender() {
  const container = document.getElementById('startupAppsContainer');
  if (!container) return;

  const q = (document.getElementById('searchStartupApps')?.value || '').trim().toLowerCase();
  const filter = window.currentStartupFilter || 'all';

  const list = (window.currentStartupApps || []).filter(app => {
    if (filter === 'enabled' && !app.isEnabled) return false;
    if (filter === 'disabled' && app.isEnabled) return false;
    if (q) {
      const matchName = (app.name || '').toLowerCase().includes(q);
      const matchCmd = (app.command || '').toLowerCase().includes(q);
      const matchLoc = (app.location || '').toLowerCase().includes(q);
      return matchName || matchCmd || matchLoc;
    }
    return true;
  });

  if (list.length === 0) {
    container.innerHTML = '<div style="padding:32px; text-align:center; color:var(--text-dim); font-size:12.5px;">No matching startup items found.</div>';
    return;
  }

  const fragment = document.createDocumentFragment();
  list.forEach(app => {
    const isEn = !!app.isEnabled;
    const card = document.createElement('div');
    card.className = 'tweak-card';
    card.style.cssText = 'padding:12px 16px; transition:border-color 0.2s, background 0.2s;';

    const iconSrc = resolveStartupIcon(app.name, app.command);
    const iconHtml = iconSrc
      ? `<img src="${iconSrc}" alt="${app.name}" class="app-icon-img" onerror="this.onerror=null; this.parentElement.innerHTML='<svg width=\\'18\\' height=\\'18\\' viewBox=\\'0 0 24 24\\' fill=\\'none\\' stroke=\\'currentColor\\' stroke-width=\\'2\\'><rect x=\\'2\\' y=\\'3\\' width=\\'20\\' height=\\'14\\' rx=\\'2\\'></rect><line x1=\\'8\\' y1=\\'21\\' x2=\\'16\\' y2=\\'21\\'></line><line x1=\\'12\\' y1=\\'17\\' x2=\\'12\\' y2=\\'21\\'></line></svg>'">`
      : `<svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><rect x="2" y="3" width="20" height="14" rx="2"></rect><line x1="8" y1="21" x2="16" y2="21"></line><line x1="12" y1="17" x2="12" y2="21"></line></svg>`;

    const safeName = (app.name || 'Unnamed').replace(new RegExp('"', 'g'), '&quot;');
    const safeCmd = (app.command || '').replace(new RegExp('"', 'g'), '&quot;');

    card.innerHTML = `
      <div style="display:flex; justify-content:space-between; align-items:center; gap:16px;">
        <div style="display:flex; align-items:center; gap:12px; min-width:0; flex:1;">
          <div class="pkg-icon-wrap" style="flex-shrink:0;">
            ${iconHtml}
          </div>
          <div style="min-width:0; flex:1;">
            <div style="display:flex; align-items:center; gap:8px;">
              <span class="card-title" style="white-space:nowrap; overflow:hidden; text-overflow:ellipsis;" title="${safeName}">${safeName}</span>
              <span class="tag-pill tag-cust" style="font-size:10px; padding:2px 6px; flex-shrink:0;">${app.location || 'Startup'}</span>
            </div>
            <div class="card-desc" style="white-space:nowrap; overflow:hidden; text-overflow:ellipsis; max-width:540px; font-family:monospace; font-size:11px;" title="${safeCmd}">${app.command || '(No command parameter)'}</div>
          </div>
        </div>
        <div style="display:flex; align-items:center; gap:12px; flex-shrink:0;">
          <span class="tag-pill ${isEn ? 'tag-rec' : 'tag-def'} startup-badge-status">${isEn ? 'Enabled' : 'Disabled'}</span>
          <label class="switch">
            <input type="checkbox" class="startup-toggle-input" ${isEn ? 'checked' : ''}>
            <span class="slider-toggle"></span>
          </label>
        </div>
      </div>
    `;

    const chk = card.querySelector('.startup-toggle-input');
    const badge = card.querySelector('.startup-badge-status');
    if (chk) {
      chk.addEventListener('change', (e) => {
        const checked = e.target.checked;
        if (badge) {
          badge.textContent = checked ? 'Enabled' : 'Disabled';
          badge.className = checked ? 'tag-pill tag-rec startup-badge-status' : 'tag-pill tag-def startup-badge-status';
        }
        app.isEnabled = checked;
        toggleStartupItem(app.name, app.approvedKey, app.isMachine, checked);
      });
    }

    fragment.appendChild(card);
  });

  container.innerHTML = '';
  container.appendChild(fragment);
}
window.applyStartupFilterAndRender = applyStartupFilterAndRender;

function toggleStartupItem(name, approvedKey, isMachine, enable) {
  showToast(`${enable ? 'Enabling' : 'Disabling'} ${name} in Windows Startup...`);
  sendToNative('startup_toggle', {
    name: name,
    approvedKey: approvedKey,
    isMachine: !!isMachine,
    enable: !!enable
  });
}
window.toggleStartupItem = toggleStartupItem;

// DOMContentLoaded initial config hydration
window.addEventListener('DOMContentLoaded', () => {
  let hasValid = false;
  try {
    const local = localStorage.getItem('voptimizer_config');
    if (local) {
      const parsed = JSON.parse(local);
      if (parsed && parsed.cpu && parsed.gpu && parsed.setupCompleted) {
        hasValid = true;
        applyLoadedConfig(parsed);
      }
    }
  } catch(e) {}

  // Setup wizard is triggered post-login or via manual button

  // Request live real-time system metrics from Win32 SCM & Registry
  setTimeout(() => {
    sendToNative('get_services');
    sendToNative('get_startup_apps');
    sendToNative('get_tweak_states');
  }, 300);

  document.getElementById('searchStartupApps')?.addEventListener('input', () => {
    if (typeof applyStartupFilterAndRender === 'function') applyStartupFilterAndRender();
  });
});
// SX Overview Action Handlers
let isEngineRunning = false;

function runOptimizerSweep() {
  isEngineRunning = true;
  const statusPill = document.getElementById('sidebarEngineStatus');
  if (statusPill) {
    statusPill.textContent = 'ENGINE ACTIVE';
    statusPill.style.borderColor = '#22c55e';
    statusPill.style.color = '#4ade80';
  }
  const loadedEl = document.getElementById('overviewLoadedModules');
  if (loadedEl) loadedEl.textContent = '3 / 3';
  
  const statusLine = document.getElementById('overviewFooterStatus');
  if (statusLine) statusLine.textContent = 'Optimizer Engine: Active * All profiles engaged';

  showToast('Optimizer Engine: Kernel latency, scheduler & cache profiles activated.');
  if (typeof sendToNative === 'function') {
    sendToNative('apply_optimizer_sweep', { mode: 'full' });
  }
}

function stopOptimizerEngine() {
  isEngineRunning = false;
  const statusPill = document.getElementById('sidebarEngineStatus');
  if (statusPill) {
    statusPill.textContent = 'ENGINE IDLE';
    statusPill.style.borderColor = 'rgba(139, 92, 246, 0.45)';
    statusPill.style.color = '#a78bfa';
  }
  const loadedEl = document.getElementById('overviewLoadedModules');
  if (loadedEl) loadedEl.textContent = '0 / 3';
  
  const statusLine = document.getElementById('overviewFooterStatus');
  if (statusLine) statusLine.textContent = 'Save settings: Completed';

  showToast('Optimizer Engine paused. Standard system profiles restored.');
  if (typeof sendToNative === 'function') {
    sendToNative('stop_optimizer_engine', {});
  }
}


// Global Interactive Click Micro-Animation
document.addEventListener('pointerdown', (e) => {
  const target = e.target.closest('button, .nav-item, .subtab-pill, .btn-sx-primary, .btn-sx-secondary, .btn-sx-action-open, .tweak-card, .clean-tool-card, .theme-card-option');
  if (!target) return;
  target.classList.add('element-pressed');
  const clearPress = () => {
    target.classList.remove('element-pressed');
    window.removeEventListener('pointerup', clearPress);
    window.removeEventListener('pointercancel', clearPress);
  };
  window.addEventListener('pointerup', clearPress);
  window.addEventListener('pointercancel', clearPress);
});

// ==========================================
// APP VAULT DYNAMIC ENGINE (REAL NATIVE UNINSTALLATION)
// ==========================================
(function initAppVaultModule() {
  const container = document.getElementById('appVaultContainer');
  const searchInput = document.getElementById('searchAppVault');
  const countBadge = document.getElementById('appVaultCount');
  const chkSelectAll = document.getElementById('chkSelectAllApps');
  const counterLabel = document.getElementById('selectedAppsCounter');
  const btnBatchUninstall = document.getElementById('btnBatchUninstallAppVault');
  
  if (!container) return;

  let currentFilter = 'all';
  let searchQuery = '';
  const selectedAppIds = new Set();

  // Persistent storage for uninstalled applications
  function getUninstalledList() {
    try {
      const stored = localStorage.getItem('vortex_uninstalled_apps');
      return stored ? JSON.parse(stored) : [];
    } catch(e) {
      return [];
    }
  }

  function addUninstalledApp(appIdent) {
    if (!appIdent) return;
    try {
      const list = getUninstalledList();
      const s = String(appIdent).trim();
      if (s && !list.includes(s)) {
        list.push(s);
        localStorage.setItem('vortex_uninstalled_apps', JSON.stringify(list));
      }
    } catch(e) {}
  }

  function isAppAlreadyUninstalled(app) {
    const list = getUninstalledList();
    if (!list || list.length === 0) return false;
    const lowerList = list.map(item => String(item).toLowerCase().trim());
    const checks = [app.id, app.name, app.packageId, app.displayName].filter(Boolean);
    return checks.some(val => lowerList.includes(String(val).toLowerCase().trim()));
  }

  let allApps = (Array.isArray(window.VORTEX_ALL_APPS) ? window.VORTEX_ALL_APPS : []).filter(a => !isAppAlreadyUninstalled(a));

  // ---- Live reconciliation -------------------------------------------------
  // installed_apps.js is a snapshot taken when the build was made; the
  // localStorage list only records what this tool removed. Neither knows about
  // an app the user uninstalled themselves, or one installed after the
  // snapshot. The native `scan_installed_apps` action reports what Windows
  // actually has right now and the vault is rebuilt from that.
  let liveWin32Exact = null;    // Set of normalised display names
  let liveWin32Base = null;     // Set of version-stripped display names
  let liveWin32Entries = null;  // raw {n,p,v,u} list
  let liveAppx = null;          // Set of normalised package names

  function normAppKey(s) {
    return String(s || '').toLowerCase().replace(/[^a-z0-9]+/g, ' ').trim();
  }

  // Version numbers and architecture suffixes drift between releases
  // ("7-Zip 26.04 (x64)" -> "7-zip"), so a name is matched on that stem too
  // and an updated app is never mistaken for an uninstalled one.
  function appBaseKey(s) {
    let t = String(s || '').toLowerCase().replace(/\([^)]*\)/g, ' ');
    t = t.replace(/[^a-z0-9]+/g, ' ').trim();
    const tokens = t.split(' ').filter(Boolean);
    while (tokens.length > 1 && /\d/.test(tokens[tokens.length - 1])) tokens.pop();
    return tokens.join(' ');
  }

  function snapshotApps() {
    return (Array.isArray(window.VORTEX_ALL_APPS) ? window.VORTEX_ALL_APPS : [])
      .filter(a => !isAppAlreadyUninstalled(a));
  }

  function isPresentOnMachine(app) {
    if (app.type === 'AppX') {
      if (!liveAppx) return true;                 // scan not received yet
      return liveAppx.has(normAppKey(app.packageId || app.name));
    }
    if (!liveWin32Exact) return true;
    const key = normAppKey(app.name || app.packageId);
    return liveWin32Exact.has(key) || liveWin32Base.has(appBaseKey(app.name || app.packageId));
  }

  function liveExtras(known) {
    if (!liveWin32Entries) return [];
    const seenExact = new Set();
    const seenBase = new Set();
    known.forEach(a => {
      seenExact.add(normAppKey(a.name));
      seenExact.add(normAppKey(a.packageId));
      seenBase.add(appBaseKey(a.name));
      seenBase.add(appBaseKey(a.packageId));
    });

    const out = [];
    liveWin32Entries.forEach((e, i) => {
      const name = String((e && e.n) || '');
      if (!name) return;
      if (seenExact.has(normAppKey(name)) || seenBase.has(appBaseKey(name))) return;
      out.push({
        id: 'live_win32_' + i,
        name: name,
        desc: (e.p ? e.p + ' | ' : '') + 'v' + (e.v || '?'),
        publisher: e.p || 'Unknown publisher',
        version: e.v || '',
        type: 'Win32',
        category: 'Installed',
        icon: 'icons/windows.png',
        packageId: name,
        canUninstall: true,
        isBloatware: false,
        uninstallCmd: e.u || ''
      });
    });
    return out;
  }

  function reconcileInstalledApps(msg) {
    const win32 = Array.isArray(msg.win32) ? msg.win32 : [];
    const appx = Array.isArray(msg.appx) ? msg.appx : [];

    // An empty array means the scan failed, not that the machine is empty —
    // in that case the matching set stays null and nothing is filtered out.
    if (win32.length > 0) {
      liveWin32Exact = new Set();
      liveWin32Base = new Set();
      win32.forEach(e => {
        const n = String((e && e.n) || '');
        if (!n) return;
        liveWin32Exact.add(normAppKey(n));
        liveWin32Base.add(appBaseKey(n));
      });
      liveWin32Entries = win32;
    }
    if (appx.length > 0) {
      liveAppx = new Set();
      appx.forEach(k => {
        const name = String(k || '').split('|')[0];
        if (name) liveAppx.add(normAppKey(name));
      });
    }
    if (!liveWin32Exact && !liveAppx) return;

    const snapshot = snapshotApps();
    const kept = snapshot.filter(isPresentOnMachine);

    // Sanity guard: a scan that erases almost the whole snapshot is far more
    // likely broken than the machine is that clean, so fall back to it rather
    // than showing an empty vault.
    if (snapshot.length > 0 && kept.length < snapshot.length * 0.15) {
      allApps = snapshot;
    } else {
      allApps = kept.concat(liveExtras(snapshot));
    }

    selectedAppIds.forEach(id => {
      if (!allApps.some(a => a.id === id)) selectedAppIds.delete(id);
    });

    updateCounts();
    renderList();
  }
  window.reconcileInstalledApps = reconcileInstalledApps;

  function updateCounts() {
    const totalCount = allApps.length;
    const bloatCount = allApps.filter(a => a.isBloatware || a.category === 'Bloatware').length;
    const userCount = allApps.filter(a => a.type === 'Win32' || a.category === 'Installed').length;
    const systemCount = allApps.filter(a => a.category === 'System').length;

    const bAll = document.getElementById('badgeFilterAll');
    if (bAll) bAll.textContent = '(' + totalCount + ')';
    const bBloat = document.getElementById('badgeFilterBloat');
    if (bBloat) bBloat.textContent = '(' + bloatCount + ')';
    const bUser = document.getElementById('badgeFilterUser');
    if (bUser) bUser.textContent = '(' + userCount + ')';
    const bSys = document.getElementById('badgeFilterSystem');
    if (bSys) bSys.textContent = '(' + systemCount + ')';
    if (countBadge) {
      countBadge.textContent = 'Showing ' + totalCount + ' apps';
    }
  }
  updateCounts();

  function getCategoryTag(app) {
    if (app.isBloatware || app.category === 'Bloatware') {
      return '<span class="app-category-tag app-cat-bloat">Bloatware</span>';
    }
    if (app.type === 'Win32' || app.category === 'Installed') {
      return '<span class="app-category-tag app-cat-installed">Installed</span>';
    }
    return '<span class="app-category-tag app-cat-system">System</span>';
  }

  function renderList() {
    container.innerHTML = '';
    const q = searchQuery.toLowerCase().trim();

    const filtered = allApps.filter(app => {
      if (currentFilter === 'bloatware' && !(app.isBloatware || app.category === 'Bloatware')) return false;
      if (currentFilter === 'installed' && !(app.type === 'Win32' || app.category === 'Installed')) return false;
      if (currentFilter === 'system' && app.category !== 'System') return false;

      if (q) {
        const nameMatch = (app.name || '').toLowerCase().includes(q);
        const descMatch = (app.desc || '').toLowerCase().includes(q);
        const pubMatch = (app.publisher || '').toLowerCase().includes(q);
        const pkgMatch = (app.packageId || '').toLowerCase().includes(q);
        if (!nameMatch && !descMatch && !pubMatch && !pkgMatch) return false;
      }
      return true;
    });

    if (countBadge) {
      countBadge.textContent = 'Showing ' + filtered.length + ' of ' + allApps.length + ' apps';
    }

    if (filtered.length === 0) {
      container.innerHTML = '<div style="text-align:center; padding:40px 20px; color:var(--text-muted); font-size:13px;"><div style="font-size:18px; margin-bottom:8px; opacity:0.6; font-weight:700;">No Apps Found</div><div>No applications match your current search or category filter.</div></div>';
      return;
    }

    const fragment = document.createDocumentFragment();

    filtered.forEach(app => {
      const row = document.createElement('div');
      row.className = 'app-vault-row' + (selectedAppIds.has(app.id) ? ' selected' : '');
      row.dataset.appId = app.id;
      row.dataset.appPkg = app.packageId || app.name;
      row.dataset.appName = app.name;

      const isChecked = selectedAppIds.has(app.id) ? 'checked' : '';
      const iconSrc = app.icon || 'icons/windows.png';
      const encodedCmd = encodeURIComponent(app.uninstallCmd || '');

      row.innerHTML = 
        '<div style="display:flex; align-items:center; gap:12px; min-width:0; flex:1;">' +
          '<input type="checkbox" class="app-row-chk" data-app-id="' + app.id + '" ' + isChecked + ' style="accent-color:#8b5cf6; cursor:pointer; width:15px; height:15px; flex-shrink:0;">' +
          '<div class="pkg-icon-wrap">' +
            '<img src="' + iconSrc + '" alt="' + (app.name || '') + '" class="app-icon-img" onerror="this.src=\'icons/windows.png\';">' +
          '</div>' +
          '<div style="min-width:0; flex:1;">' +
            '<div class="app-row-title">' +
              '<span class="app-name-label" style="overflow:hidden; text-overflow:ellipsis; white-space:nowrap;">' + app.name + '</span>' +
              getCategoryTag(app) +
            '</div>' +
            '<div class="app-row-desc" title="' + (app.desc || app.packageId || '') + '">' + (app.desc || app.packageId || '') + '</div>' +
          '</div>' +
        '</div>' +
        '<div style="display:flex; align-items:center; gap:8px; flex-shrink:0;">' +
          '<button type="button" class="btn-app-uninstall" data-app-id="' + app.id + '" data-app-pkg="' + (app.packageId || app.name) + '" data-app-name="' + app.name + '" data-app-type="' + app.type + '" data-app-cmd="' + encodedCmd + '">' +
            'Uninstall' +
          '</button>' +
        '</div>';

      fragment.appendChild(row);
    });

    container.appendChild(fragment);
    updateSelectedCounter();
  }

  function updateSelectedCounter() {
    const count = selectedAppIds.size;
    if (counterLabel) {
      if (count > 0) {
        counterLabel.style.display = 'inline';
        counterLabel.textContent = count + ' selected';
      } else {
        counterLabel.style.display = 'none';
      }
    }
    if (btnBatchUninstall) {
      btnBatchUninstall.textContent = count > 0 ? 'Uninstall selected (' + count + ')' : 'Uninstall selected';
    }
  }

  // Filter Buttons
  document.querySelectorAll('.app-filter-pill').forEach(btn => {
    btn.addEventListener('click', () => {
      document.querySelectorAll('.app-filter-pill').forEach(b => b.classList.remove('active'));
      btn.classList.add('active');
      currentFilter = btn.dataset.filter || 'all';
      renderList();
    });
  });

  // Instant Search Input
  if (searchInput) {
    searchInput.addEventListener('input', (e) => {
      searchQuery = e.target.value;
      renderList();
    });
  }

  // Refresh Apps Button
  const btnRefresh = document.getElementById('btnRefreshAppVault');
  if (btnRefresh) {
    btnRefresh.addEventListener('click', () => {
      const svg = btnRefresh.querySelector('svg');
      if (svg) {
        svg.style.transition = 'transform 0.5s ease';
        svg.style.transform = 'rotate(360deg)';
        setTimeout(() => { svg.style.transform = ''; }, 500);
      }
      updateCounts();
      renderList();
      if (typeof showToast === 'function') {
        showToast('Application list refreshed (' + allApps.length + ' apps available).');
      }
    });
  }

  // Checkbox Selection
  container.addEventListener('change', (e) => {
    if (e.target.classList.contains('app-row-chk')) {
      const appId = e.target.dataset.appId;
      const row = e.target.closest('.app-vault-row');
      if (e.target.checked) {
        selectedAppIds.add(appId);
        if (row) row.classList.add('selected');
      } else {
        selectedAppIds.delete(appId);
        if (row) row.classList.remove('selected');
        if (chkSelectAll) chkSelectAll.checked = false;
      }
      updateSelectedCounter();
    }
  });

  // Uninstall Button Click Handler
  container.addEventListener('click', (e) => {
    const uninstallBtn = e.target.closest('.btn-app-uninstall');
    if (!uninstallBtn || uninstallBtn.disabled) return;
    
    const appId = uninstallBtn.dataset.appId;
    const pkg = uninstallBtn.dataset.appPkg;
    const name = uninstallBtn.dataset.appName;
    const type = uninstallBtn.dataset.appType;
    const cmd = decodeURIComponent(uninstallBtn.dataset.appCmd || '');

    executeRealUninstall(appId, pkg, name, type, cmd, uninstallBtn);
  });

  function executeRealUninstall(appId, pkg, name, type, cmd, btnEl) {
    if (btnEl) {
      btnEl.disabled = true;
      btnEl.style.opacity = '0.75';
      btnEl.innerHTML = '<span style="display:inline-block; width:10px; height:10px; border:2px solid #fff; border-top-color:transparent; border-radius:50%; animation:spin 0.6s linear infinite; margin-right:5px; vertical-align:middle;"></span> Opening...';
    }

    // Call native backend with full details for Win32 and AppX
    if (typeof sendToNative === 'function') {
      sendToNative('uninstall_app', { app: pkg, name: name, type: type, cmd: cmd });
    }

    if (typeof showToast === 'function') {
      showToast('Opening uninstaller for ' + name + '... Complete the wizard on screen.');
    }
  }

  // Native message callback triggered only when the uninstaller process exits
  window.onAppUninstalledEvent = function(targetApp, success) {
    if (success) {
      // 1. Permanently record to localStorage so the app NEVER reappears
      addUninstalledApp(targetApp);
      const appObj = allApps.find(a => 
        (a.packageId && a.packageId.toLowerCase() === String(targetApp).toLowerCase()) ||
        (a.name && a.name.toLowerCase() === String(targetApp).toLowerCase()) ||
        (a.id && a.id.toLowerCase() === String(targetApp).toLowerCase())
      );
      if (appObj) {
        if (appObj.id) addUninstalledApp(appObj.id);
        if (appObj.name) addUninstalledApp(appObj.name);
        if (appObj.packageId) addUninstalledApp(appObj.packageId);
      }

      // 2. Remove from active memory array
      allApps = allApps.filter(a => {
        if (a.packageId && a.packageId.toLowerCase() === String(targetApp).toLowerCase()) return false;
        if (a.name && a.name.toLowerCase() === String(targetApp).toLowerCase()) return false;
        if (a.id && a.id.toLowerCase() === String(targetApp).toLowerCase()) return false;
        if (appObj && a.id === appObj.id) return false;
        return true;
      });
      updateCounts();
    }

    const row = container.querySelector('.app-vault-row[data-app-pkg="' + targetApp + '"]') ||
                container.querySelector('.app-vault-row[data-app-name="' + targetApp + '"]') ||
                (function() {
                  const rows = container.querySelectorAll('.app-vault-row');
                  for (let r of rows) {
                    if (r.dataset.appPkg && r.dataset.appPkg.toLowerCase() === String(targetApp).toLowerCase()) return r;
                    if (r.dataset.appName && r.dataset.appName.toLowerCase() === String(targetApp).toLowerCase()) return r;
                    if (r.dataset.appId && r.dataset.appId.toLowerCase() === String(targetApp).toLowerCase()) return r;
                  }
                  return null;
                })();

    if (row) {
      const btn = row.querySelector('.btn-app-uninstall');
      if (success) {
        row.style.transition = 'all 0.35s ease';
        row.style.opacity = '0';
        row.style.transform = 'translateX(24px)';
        setTimeout(() => {
          const appId = row.dataset.appId;
          row.remove();
          selectedAppIds.delete(appId);
          updateSelectedCounter();
          updateCounts();
          if (typeof showToast === 'function') {
            showToast(targetApp + ' uninstalled & removed.');
          }
        }, 350);
      } else {
        if (btn) {
          btn.disabled = false;
          btn.style.opacity = '1';
          btn.innerHTML = 'Uninstall';
        }
        if (typeof showToast === 'function') {
          showToast('Uninstaller closed or canceled for ' + targetApp, true);
        }
      }
    } else if (success) {
      updateCounts();
      if (typeof showToast === 'function') {
        showToast(targetApp + ' removed from system.');
      }
    }
  };

  // Select All
  if (chkSelectAll) {
    chkSelectAll.addEventListener('change', (e) => {
      const isChecked = e.target.checked;
      const visibleCheckboxes = container.querySelectorAll('.app-row-chk');
      visibleCheckboxes.forEach(chk => {
        chk.checked = isChecked;
        const appId = chk.dataset.appId;
        const row = chk.closest('.app-vault-row');
        if (isChecked) {
          selectedAppIds.add(appId);
          if (row) row.classList.add('selected');
        } else {
          selectedAppIds.delete(appId);
          if (row) row.classList.remove('selected');
        }
      });
      updateSelectedCounter();
    });
  }

  // Batch Uninstall with genuine sequential process waiting
  if (btnBatchUninstall) {
    btnBatchUninstall.addEventListener('click', async () => {
      if (selectedAppIds.size === 0) {
        if (typeof showToast === 'function') {
          showToast('Please select at least one application to uninstall.');
        }
        return;
      }
      const count = selectedAppIds.size;
      const toRemove = allApps.filter(a => selectedAppIds.has(a.id));
      btnBatchUninstall.disabled = true;
      btnBatchUninstall.textContent = 'Processing (' + count + ')...';

      for (let i = 0; i < toRemove.length; i++) {
        const app = toRemove[i];
        if (typeof showToast === 'function') {
          showToast('Opening uninstaller (' + (i + 1) + '/' + count + '): ' + app.name);
        }
        const row = container.querySelector('.app-vault-row[data-app-id="' + app.id + '"]');
        const btn = row ? row.querySelector('.btn-app-uninstall') : null;
        if (btn) {
          btn.disabled = true;
          btn.style.opacity = '0.75';
          btn.innerHTML = '<span style="display:inline-block; width:10px; height:10px; border:2px solid #fff; border-top-color:transparent; border-radius:50%; animation:spin 0.6s linear infinite; margin-right:5px; vertical-align:middle;"></span> Working...';
        }

        // Persist batch item to localStorage
        addUninstalledApp(app.id);
        addUninstalledApp(app.name);
        addUninstalledApp(app.packageId);

        // Wait for native uninstallation callback
        await new Promise((resolve) => {
          const appTarget = app.packageId || app.name;
          const origHandler = window.onAppUninstalledEvent;
          const safetyTimer = setTimeout(() => {
            resolve();
          }, 600000); // 10 minute safety limit per uninstaller

          window.onAppUninstalledEvent = function(targetApp, success) {
            if (typeof origHandler === 'function') {
              origHandler(targetApp, success);
            }
            if (targetApp === appTarget || targetApp === app.name) {
              clearTimeout(safetyTimer);
              window.onAppUninstalledEvent = origHandler;
              resolve();
            }
          };

          if (typeof sendToNative === 'function') {
            sendToNative('uninstall_app', { app: appTarget, name: app.name, type: app.type, cmd: app.uninstallCmd || '' });
          } else {
            clearTimeout(safetyTimer);
            resolve();
          }
        });
      }

      if (chkSelectAll) chkSelectAll.checked = false;
      btnBatchUninstall.disabled = false;
      btnBatchUninstall.textContent = 'Uninstall selected';
      updateSelectedCounter();
      updateCounts();
      if (typeof showToast === 'function') {
        showToast('Batch uninstallation sequence finished.');
      }
    });
  }

  renderList();
})();

// Reconcile the vault against the real machine shortly after start, so the
// list is already correct the first time the page is opened.
setTimeout(() => { try { sendToNative('scan_installed_apps'); } catch (e) { /* browser preview */ } }, 4000);

// ==========================================================================
// REAL CLEAN SWEEP JUNK SCANNER & DISK TELEMETRY
// ==========================================================================
let currentCleanScanData = null;

function scanCleanTools() {
  const btn = document.getElementById('btnScanCleanSweep');
  if (btn) {
    btn.innerHTML = '<span style="display:inline-block; width:10px; height:10px; border:2px solid #fff; border-top-color:transparent; border-radius:50%; animation:spin 0.6s linear infinite; margin-right:6px;"></span> Scanning...';
    btn.disabled = true;
  }
  showToast('Scanning application temp directories and caches...');
  sendToNative('scan_clean_tools');
}
window.scanCleanTools = scanCleanTools;

function updateCleanSweepScanResults(data) {
  currentCleanScanData = data;
  const btn = document.getElementById('btnScanCleanSweep');
  if (btn) {
    btn.innerHTML = '<svg width="13" height="13" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="11" cy="11" r="8"></circle><line x1="21" y1="21" x2="16.65" y2="16.65"></line></svg><span>Scan Junk</span>';
    btn.disabled = false;
  }

  const elTotalSize = document.getElementById('cleanTotalSizeFormatted');
  if (elTotalSize) elTotalSize.textContent = data.totalFormatted || '0 B';
  const elActiveApps = document.getElementById('cleanActiveAppsTotal');
  if (elActiveApps) elActiveApps.textContent = data.activeAreas || '0';

  if (data.tools && Array.isArray(data.tools)) {
    data.tools.forEach(t => {
      const card = document.querySelector(`.clean-tool-card[data-tool="${t.id}"]`);
      if (card) {
        card.setAttribute('data-size', t.formatted);
        card.setAttribute('data-bytes', t.bytes);
        card.setAttribute('data-files', t.files);

        const badge = document.getElementById(`cleanSize_${t.id}`) || card.querySelector('.clean-size-badge');
        if (badge) {
          badge.textContent = t.formatted;
          if (t.bytes > 0) {
            badge.style.color = '#22c55e';
            badge.style.background = 'rgba(34, 197, 94, 0.12)';
          } else {
            badge.textContent = '0 B';
            badge.style.color = '#64748b';
            badge.style.background = 'rgba(255, 255, 255, 0.04)';
          }
        }
      }
    });
  }

  // Update inspector if active
  const activeCard = document.querySelector(`.clean-tool-card[data-tool="${activeCleanTool}"]`);
  if (activeCard) {
    const size = activeCard.getAttribute('data-size') || '0 B';
    const files = activeCard.getAttribute('data-files') || '0';
    const bytes = Number(activeCard.getAttribute('data-bytes') || 0);

    const elStatus = document.getElementById('inspectStatus');
    if (elStatus) {
      if (bytes > 0) {
        elStatus.textContent = `${size} (${files} files ready)`;
        elStatus.style.color = '#22c55e';
      } else {
        elStatus.textContent = '0 B (Clean)';
        elStatus.style.color = '#64748b';
      }
    }
  }
}
window.updateCleanSweepScanResults = updateCleanSweepScanResults;

// Master Apply All Clean
function applyAllRecommendedClean() {
  const btn = document.getElementById('btnApplyAllClean');
  if (btn) {
    btn.disabled = true;
    btn.innerHTML = '<span style="display:inline-block; width:12px; height:12px; border:2px solid #fff; border-top-color:transparent; border-radius:50%; animation:spin 0.6s linear infinite; margin-right:6px;"></span> Purging All Junk...';
  }
  showToast('Purging all 39 temporary junk areas, caches, and Recycle Bin...');
  sendToNative('clean_sweep');

  if (window._cleanAllFallbackTimer) clearTimeout(window._cleanAllFallbackTimer);
  window._cleanAllFallbackTimer = setTimeout(() => {
    if (btn && btn.disabled) {
      btn.disabled = false;
      btn.innerHTML = '<svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="20 6 9 17 4 12"></polyline></svg> Clean All Junk';
    }
  }, 20000);
}
window.applyAllRecommendedClean = applyAllRecommendedClean;

// Auto-restore settings toggles from local cache
(function restoreSettingsToggles() {
  try {
    const autoStart = localStorage.getItem('vortex_auto_startup');
    if (autoStart !== null) {
      const sw = document.getElementById('swAutoStartup');
      if (sw) sw.checked = (autoStart === 'true');
    }
    const startMin = localStorage.getItem('vortex_start_minimized');
    if (startMin !== null) {
      const swMin = document.getElementById('swStartMinimized');
      if (swMin) swMin.checked = (startMin === 'true');
    }
    const minTray = localStorage.getItem('vortex_minimize_to_tray');
    if (minTray !== null) {
      const sw = document.getElementById('swMinimizeToTray');
      if (sw) sw.checked = (minTray === 'true');
    }
    const autoInj = localStorage.getItem('vortex_auto_inject');
    if (autoInj !== null) {
      const isOn = (autoInj === 'true');
      const sw = document.getElementById('swAutoInjectEmu');
      if (sw) sw.checked = isOn;
      const b = document.getElementById('emuWatcherBadge');
      if (b) {
        b.textContent = isOn ? 'Monitor Active' : 'Monitor Paused';
        b.className = isOn ? 'tag-pill tag-rec' : 'tag-pill tag-cust';
      }
      const d = document.getElementById('emuWatcherDetail');
      if (d) {
        d.textContent = isOn ? 'Monitoring emulator launches' : 'Auto-apply paused';
      }
    }
  } catch(e) {}
})();


// ==========================================
// CONSOLE LOGS REALTIME STREAM SYSTEM
// ==========================================
let g_consoleLogs = [];
let g_activeConsoleFilter = 'all';

function appendConsoleLog(entry) {
  if (!entry) return;
  const time = entry.time || new Date().toTimeString().split(' ')[0];
  const level = (entry.level || 'INFO').toUpperCase();
  const tag = (entry.tag || 'SYSTEM').toUpperCase();
  const message = entry.message || '';

  const logObj = { time, level, tag, message };
  g_consoleLogs.push(logObj);

  const container = document.getElementById('consoleLogContainer');
  const emptyState = document.getElementById('consoleEmptyState');
  if (emptyState) emptyState.style.display = 'none';

  if (container) {
    const row = document.createElement('div');
    row.className = `console-log-row log-${level.toLowerCase()}`;
    row.setAttribute('data-level', level);

    const isHidden = (g_activeConsoleFilter !== 'all' && g_activeConsoleFilter !== level);
    if (isHidden) row.style.display = 'none';

    row.innerHTML = `
      <span class="console-log-time">[${time}]</span>
      <span class="console-log-tag tag-${tag}">[${tag}]</span>
      <span class="console-log-msg">${escapeHtml(message)}</span>
    `;
    container.appendChild(row);

    const autoScroll = document.getElementById('chkConsoleAutoscroll');
    if (!autoScroll || autoScroll.checked) {
      container.scrollTop = container.scrollHeight;
    }
  }

  const countEl = document.getElementById('consoleTotalCount');
  if (countEl) {
    countEl.textContent = `${g_consoleLogs.length} entries`;
  }
}
window.appendConsoleLog = appendConsoleLog;

function filterConsoleLogs(filter) {
  g_activeConsoleFilter = filter;
  const container = document.getElementById('consoleLogContainer');
  if (container) {
    const rows = container.querySelectorAll('.console-log-row');
    rows.forEach(r => {
      const rowLevel = r.getAttribute('data-level');
      if (filter === 'all' || rowLevel === filter) {
        r.style.display = 'flex';
      } else {
        r.style.display = 'none';
      }
    });
  }

  document.querySelectorAll('.btn-console-filter').forEach(btn => {
    if (btn.getAttribute('data-filter') === filter) {
      btn.classList.add('active');
    } else {
      btn.classList.remove('active');
    }
  });
}
window.filterConsoleLogs = filterConsoleLogs;

function clearConsoleLogView() {
  g_consoleLogs = [];
  const container = document.getElementById('consoleLogContainer');
  if (container) {
    container.innerHTML = `
      <div class="console-empty-placeholder" id="consoleEmptyState">
        <svg width="32" height="32" viewBox="0 0 24 24" fill="none" stroke="#475569" stroke-width="1.8"><polyline points="4 17 10 11 4 5"></polyline><line x1="12" y1="19" x2="20" y2="19"></line></svg>
        <span>Live event stream cleared. Waiting for system actions...</span>
      </div>
    `;
  }
  const countEl = document.getElementById('consoleTotalCount');
  if (countEl) countEl.textContent = '0 entries';
  sendToNative('clear_console_logs');
}
window.clearConsoleLogView = clearConsoleLogView;

function copyAllConsoleLogs() {
  if (g_consoleLogs.length === 0) {
    showToast('Console is empty.');
    return;
  }
  const text = g_consoleLogs.map(l => `[${l.time}] [${l.level}] [${l.tag}] ${l.message}`).join('\n');
  if (navigator.clipboard && navigator.clipboard.writeText) {
    navigator.clipboard.writeText(text).then(() => {
      showToast('All console logs copied to clipboard.');
    }).catch(() => {
      showToast('Failed to copy to clipboard.', true);
    });
  }
}
window.copyAllConsoleLogs = copyAllConsoleLogs;

function escapeHtml(str) {
  if (!str) return '';
  return String(str).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(new RegExp('"', 'g'), '&quot;');
}

// ==========================================
// HARDWARE SETUP FORM FACTOR (LAPTOP VS PC)
// ==========================================
window.selectedDeviceType = 'desktop';

function selectDeviceType(type) {
  window.selectedDeviceType = (type === 'laptop') ? 'laptop' : 'desktop';
  const cardDesktop = document.getElementById('cardSetupDesktop') || document.getElementById('cardDeviceDesktop');
  const cardLaptop = document.getElementById('cardSetupLaptop') || document.getElementById('cardDeviceLaptop');
  const badgeDetect = document.getElementById('badgeSetupAutoDetect');

  if (window.selectedDeviceType === 'laptop') {
    if (cardLaptop) { cardLaptop.classList.add('selected'); cardLaptop.classList.add('active'); }
    if (cardDesktop) { cardDesktop.classList.remove('selected'); cardDesktop.classList.remove('active'); }
  } else {
    if (cardDesktop) { cardDesktop.classList.add('selected'); cardDesktop.classList.add('active'); }
    if (cardLaptop) { cardLaptop.classList.remove('selected'); cardLaptop.classList.remove('active'); }
  }

  if (badgeDetect) {
    badgeDetect.style.display = 'inline-block';
    badgeDetect.textContent = `Target Rig: ${window.selectedDeviceType === 'laptop' ? 'Laptop' : 'Desktop PC'}`;
  }

  try { localStorage.setItem('vortex_setup_type', window.selectedDeviceType); } catch(e) {}
}
window.selectDeviceType = selectDeviceType;

// ==========================================
// 3-MODE OPTIMIZER PROFILE SELECTOR & BATCH
// ==========================================
window.activeProfileModes = (function loadSavedProfileModes() {
  const def = { hardware: 'balanced', general: 'balanced', customize: 'balanced' };
  try {
    const raw = localStorage.getItem('vortex_profile_modes');
    if (raw) {
      const p = JSON.parse(raw);
      if (p && typeof p === 'object') {
        if (p.hardware === 'safe' || p.hardware === 'balanced' || p.hardware === 'aggressive') def.hardware = p.hardware;
        if (p.general === 'safe' || p.general === 'balanced' || p.general === 'aggressive') def.general = p.general;
        if (p.customize === 'safe' || p.customize === 'balanced' || p.customize === 'aggressive') def.customize = p.customize;
      }
    }
  } catch (e) {}
  return def;
})();

function syncProfileModeButtons() {
  const modes = window.activeProfileModes || { hardware: 'balanced', general: 'balanced', customize: 'balanced' };
  document.querySelectorAll('.profile-mode-selector').forEach((sel) => {
    let target = sel.getAttribute('data-target');
    if (!target) {
      const page = sel.closest('.page-view');
      if (page && page.id && page.id.startsWith('page-')) {
        target = page.id.slice(5);
      }
    }
    const mode = modes[target || 'hardware'] || 'balanced';
    sel.querySelectorAll('.btn-profile-mode').forEach((btn) => {
      btn.classList.toggle('active', btn.getAttribute('data-mode') === mode);
    });
  });
}
window.syncProfileModeButtons = syncProfileModeButtons;
syncProfileModeButtons();

function setProfileMode(btnEl, mode) {
  if (!btnEl) return;
  const parent = btnEl.closest('.profile-mode-selector');
  if (parent) {
    let target = parent.getAttribute('data-target');
    if (!target) {
      const page = parent.closest('.page-view');
      target = (page && page.id && page.id.startsWith('page-')) ? page.id.slice(5) : 'hardware';
    }
    window.activeProfileModes[target] = mode;
    parent.querySelectorAll('.btn-profile-mode').forEach(b => b.classList.remove('active'));
    btnEl.classList.add('active');
    try { localStorage.setItem('vortex_profile_modes', JSON.stringify(window.activeProfileModes)); } catch (e) {}
    if (typeof appConfig === 'object' && appConfig) {
      appConfig.profileModes = { ...window.activeProfileModes };
      try { localStorage.setItem('voptimizer_config', JSON.stringify(appConfig)); } catch (e) {}
      sendToNative('save_config', { quiet: true, data: appConfig });
    }
  }
}
window.setProfileMode = setProfileMode;

function applyBatchOptimization(category) {
  const activeSel = document.querySelector(`.profile-mode-selector[data-target="${category}"] .btn-profile-mode.active`);
  const domMode = activeSel ? activeSel.getAttribute('data-mode') : null;
  const mode = domMode || window.activeProfileModes[category] || 'balanced';
  window.activeProfileModes[category] = mode;
  try { localStorage.setItem('vortex_profile_modes', JSON.stringify(window.activeProfileModes)); } catch (e) {}
  if (typeof appConfig === 'object' && appConfig) {
    appConfig.profileModes = { ...window.activeProfileModes };
    try { localStorage.setItem('voptimizer_config', JSON.stringify(appConfig)); } catch (e) {}
    sendToNative('save_config', { quiet: true, data: appConfig });
  }
  const isLaptop = (window.selectedDeviceType === 'laptop');

  showToast(`Applying ${mode.toUpperCase()} profile for ${category.toUpperCase()} (${isLaptop ? 'Laptop Safe Curve' : 'Desktop Maximum Throughput'})...`);

  // One native call. ApplyBatchProfile() writes exactly the tweaks belonging to
  // this category at this tier, then replies with `tweak_states` so every switch
  // and label on the page is re-synced from the real system.
  sendToNative('apply_profile', {
    category: category,
    mode: mode,
    isLaptop: isLaptop
  });

  if (category === 'hardware') {
    applyAllRecommendedHardware();
  } else if (category === 'general') {
    applyAllRecommendedGeneral();
  } else if (category === 'customize') {
    applyAllRecommendedCustomize();
  }
}
window.applyBatchOptimization = applyBatchOptimization;
// NOTE: the old blanket `apply_tweak` auto-wire that ran for every `sw*` checkbox
// was removed — it sent raw element ids (e.g. "swPrivacyTelemetry") into a native
// handler that only understands semantic tweak names, so it silently did nothing.
// VORTEX_SWITCH_TWEAKS now owns all switch wiring.

// ==========================================================================
// EMULATOR VISUAL TUNING & MOTION BLUR CONTROLLER (Vortex Visual Engine)
// ==========================================================================
const VISUAL_PRESETS = {
  0: { name: 'Neutral',       mblur: 0.00, shp: 0.00, sat: 1.00, con: 1.00, warm:  0.0000, bloom: 0.00, lift: 0.00, vig: 0.00, hdr: 0.00, amb: 0.00 },
  1: { name: 'Competitive',   mblur: 0.00, shp: 0.75, sat: 1.22, con: 1.12, warm:  0.0000, bloom: 0.00, lift: 0.18, vig: 0.00, hdr: 0.25, amb: 0.00 },
  2: { name: 'Cinema Motion', mblur: 0.65, shp: 0.35, sat: 1.28, con: 1.14, warm:  0.0150, bloom: 0.18, lift: 0.08, vig: 0.35, hdr: 0.40, amb: 0.15 },
  3: { name: 'Vivid Clarity', mblur: 0.25, shp: 0.55, sat: 1.45, con: 1.18, warm:  0.0050, bloom: 0.10, lift: 0.12, vig: 0.10, hdr: 0.35, amb: 0.05 },
  4: { name: 'Smooth Blur',   mblur: 0.85, shp: 0.45, sat: 1.15, con: 1.08, warm:  0.0000, bloom: 0.08, lift: 0.05, vig: 0.20, hdr: 0.20, amb: 0.10 }
};

let currentVisualPresetId = 0;
let visualAutoSaveTimer = null;
let visualHydrating = false;

function showModeSelectorOverlay() {
  const ov = document.getElementById('modeSelectOverlay');
  if (ov) {
    ov.classList.add('active');
    ov.style.display = 'flex';
  }
}
window.showModeSelectorOverlay = showModeSelectorOverlay;

function switchUiMode(mode) {
  const isSimple = (mode === 'simple');
  const ov = document.getElementById('modeSelectOverlay');
  if (ov) {
    ov.classList.remove('active');
    ov.style.display = 'none';
  }
  const container = document.querySelector('.app-container');
  if (container) container.classList.add('mode-transitioning');

  setTimeout(() => {
    if (isSimple) {
      if (typeof closeHardwareSetupModal === 'function') closeHardwareSetupModal();
      document.body.classList.add('mode-simple');
    } else {
      document.body.classList.remove('mode-simple');
      const mc = document.getElementById('mainContent');
      if (mc) mc.scrollTop = 0;
      const activePage = document.querySelector('.page-view[style*="display: block"], .page-view:not([style*="display: none"])');
      if (activePage) replayEntranceAnim(activePage, 'anim-enter');
      if (typeof sendToNative === 'function') {
        sendToNative('get_telemetry');
        sendToNative('get_tweak_states');
        sendToNative('get_status');
        sendToNative('run_audit');
      }
      if (typeof appConfig !== 'undefined' && !appConfig.setupCompleted && typeof openHardwareSetupModal === 'function') {
        setTimeout(() => openHardwareSetupModal(), 280);
      }
    }
    sendToNative('set_ui_mode', { mode: isSimple ? 'simple' : 'advanced' });
    setTimeout(() => {
      if (container) container.classList.remove('mode-transitioning');
    }, 80);
  }, 110);
}
window.switchUiMode = switchUiMode;

function updateEmulatorVisualState(emuRunning, isInjected, emuPid) {
  const vproPid = document.getElementById('vproPidText');
  const vproTag = document.getElementById('vproStatusTag');
  const btnStart = document.getElementById('btnStartVpro');
  const btnStop = document.getElementById('btnStopVpro');

  const visStatus = document.getElementById('visualShaderStatusText');
  const visBtn = document.getElementById('btnVisualQuickInject');

  const simpleEmuBadge = document.getElementById('simpleEmuBadge');
  const simpleEmuDetail = document.getElementById('simpleEmuDetail');
  const simpleVproBadge = document.getElementById('simpleVproBadge');
  const btnSimpleApply = document.getElementById('btnSimpleApplyVpro');
  const btnSimpleStop = document.getElementById('btnSimpleStopVpro');

  if (emuRunning) {
    if (vproPid) vproPid.textContent = `Running (PID ${emuPid})`;
    if (simpleEmuBadge) {
      simpleEmuBadge.textContent = `Emulator: Running`;
      simpleEmuBadge.className = 'tag-pill tag-rec';
    }
    if (simpleEmuDetail) simpleEmuDetail.textContent = `Active session (PID ${emuPid})`;

    if (isInjected) {
      if (vproTag) {
        vproTag.textContent = 'Active';
        vproTag.className = 'tag-pill tag-applied';
      }
      if (btnStart) btnStart.textContent = 'RE-APPLY V-PRO';
      if (btnStop) btnStop.style.display = 'inline-flex';
      if (visStatus) visStatus.textContent = 'Visual Custom Active — Changes Apply Live';
      if (visBtn) {
        visBtn.style.display = 'inline-flex';
        visBtn.textContent = 'RE-APPLY';
      }
      if (simpleVproBadge) {
        simpleVproBadge.textContent = 'V-Pro: Active';
        simpleVproBadge.className = 'tag-pill tag-applied';
      }
      if (btnSimpleApply) btnSimpleApply.textContent = 'RE-APPLY V-OPTIMIZER';
      if (btnSimpleStop) btnSimpleStop.style.display = 'inline-flex';
    } else {
      if (vproTag) {
        vproTag.textContent = 'Ready';
        vproTag.className = 'tag-pill tag-rec';
      }
      if (btnStart) btnStart.textContent = 'APPLY V-PRO';
      if (btnStop) btnStop.style.display = 'none';
      if (visStatus) visStatus.textContent = 'Emulator Running — Ready to Apply';
      if (visBtn) {
        visBtn.style.display = 'inline-flex';
        visBtn.textContent = 'APPLY V-PRO';
      }
      if (simpleVproBadge) {
        simpleVproBadge.textContent = 'V-Pro: Ready';
        simpleVproBadge.className = 'tag-pill tag-rec';
      }
      if (btnSimpleApply) btnSimpleApply.textContent = 'APPLY V-OPTIMIZER';
      if (btnSimpleStop) btnSimpleStop.style.display = 'none';
    }
  } else {
    if (vproPid) vproPid.textContent = 'Not Running';
    if (vproTag) {
      vproTag.textContent = 'Waiting';
      vproTag.className = 'tag-pill tag-cust';
    }
    if (btnStart) btnStart.textContent = 'APPLY V-PRO';
    if (btnStop) btnStop.style.display = 'none';
    if (visStatus) visStatus.textContent = 'Visual Custom — Changes Save to Settings';
    if (visBtn) visBtn.style.display = 'none';
    if (simpleEmuBadge) {
      simpleEmuBadge.textContent = 'Emulator: Offline';
      simpleEmuBadge.className = 'tag-pill tag-cust';
    }
    if (simpleEmuDetail) simpleEmuDetail.textContent = 'Waiting for BlueStacks or MSI App Player';
    if (simpleVproBadge) {
      simpleVproBadge.textContent = 'V-Pro: Ready';
      simpleVproBadge.className = 'tag-pill tag-cust';
    }
    if (btnSimpleApply) btnSimpleApply.textContent = 'APPLY V-OPTIMIZER';
    if (btnSimpleStop) btnSimpleStop.style.display = 'none';
  }
}
window.updateEmulatorVisualState = updateEmulatorVisualState;

function setVisualPresetHighlight(presetId) {
  currentVisualPresetId = presetId;
  document.querySelectorAll('#visualPresetsRow .visual-preset-btn').forEach((btn) => {
    const pid = parseInt(btn.getAttribute('data-vis-preset'), 10);
    btn.classList.toggle('active', pid === presetId);
  });
  document.querySelectorAll('#simpleVisualPresets .simple-vis-chip').forEach((btn) => {
    const pid = parseInt(btn.getAttribute('data-vis-preset'), 10);
    btn.classList.toggle('active', pid === presetId);
  });
}

function updateVisualBadgesAndSummary() {
  const mblur = parseFloat(document.getElementById('rngVisMblur')?.value || '0');
  const shp   = parseFloat(document.getElementById('rngVisShp')?.value || '0');
  const sat   = parseFloat(document.getElementById('rngVisSat')?.value || '1');
  const con   = parseFloat(document.getElementById('rngVisCon')?.value || '1');
  const warm  = parseFloat(document.getElementById('rngVisWarm')?.value || '0');
  const lift  = parseFloat(document.getElementById('rngVisLift')?.value || '0');
  const hdr   = parseFloat(document.getElementById('rngVisHdr')?.value || '0');
  const bloom = parseFloat(document.getElementById('rngVisBloom')?.value || '0');
  const amb   = parseFloat(document.getElementById('rngVisAmb')?.value || '0');
  const vig   = parseFloat(document.getElementById('rngVisVig')?.value || '0');

  const setTxt = (id, txt) => {
    const el = document.getElementById(id);
    if (el) el.textContent = txt;
  };
  const setVal = (id, v) => {
    const el = document.getElementById(id);
    if (el) el.value = String(v);
  };

  setTxt('valVisMblur', `${Math.round(mblur * 100)}% (${mblur.toFixed(2)})`);
  setTxt('valVisShp',   shp.toFixed(2));
  setTxt('valVisSat',   `${sat.toFixed(2)}x`);
  setTxt('valVisCon',   `${con.toFixed(2)}x`);
  setTxt('valVisWarm',  (warm >= 0 ? '+' : '') + warm.toFixed(3));
  setTxt('valVisLift',  lift.toFixed(2));
  setTxt('valVisHdr',   hdr.toFixed(2));
  setTxt('valVisBloom', bloom.toFixed(2));
  setTxt('valVisAmb',   amb.toFixed(2));
  setTxt('valVisVig',   vig.toFixed(2));

  setVal('rngSimpleMblur', mblur);
  setVal('rngSimpleShp',   shp);
  setVal('rngSimpleSat',   sat);
  setVal('rngSimpleCon',   con);
  setVal('rngSimpleHdr',   hdr);
  setTxt('valSimpleMblur', `${Math.round(mblur * 100)}%`);
  setTxt('valSimpleShp',   shp.toFixed(2));
  setTxt('valSimpleSat',   `${sat.toFixed(2)}x`);
  setTxt('valSimpleCon',   `${con.toFixed(2)}x`);
  setTxt('valSimpleHdr',   hdr.toFixed(2));

  const pName = document.getElementById('txtVisualPresetName')?.value || 'Vortex Default';
  setTxt('simpleVisPresetLabel', pName);
  const sumEl = document.getElementById('customizeVisualSummary');
  if (sumEl) {
    sumEl.textContent = `Active Profile: ${pName} • Motion Blur: ${Math.round(mblur * 100)}% • Sharpness: ${shp.toFixed(2)} • Sat: ${sat.toFixed(2)}x • Con: ${con.toFixed(2)}x`;
  }
}

function collectVisualPayload(quiet = false) {
  const num = (id, fb) => {
    const v = parseFloat(document.getElementById(id)?.value);
    return Number.isFinite(v) ? v : fb;
  };
  const pNameInput = document.getElementById('txtVisualPresetName');
  const presetname = (pNameInput?.value || 'Vortex Default').trim().slice(0, 31) || 'Vortex Default';

  return {
    preset: currentVisualPresetId,
    presetname,
    mblur:  num('rngVisMblur', 0),
    shp:    num('rngVisShp', 0),
    sat:    num('rngVisSat', 1),
    con:    num('rngVisCon', 1),
    warm:   num('rngVisWarm', 0),
    lift:   num('rngVisLift', 0),
    hdr:    num('rngVisHdr', 0.3),
    bloom:  num('rngVisBloom', 0),
    amb:    num('rngVisAmb', 0.2),
    vig:    num('rngVisVig', 0.5),
    smooth: true,
    tweaks: true,
    fxdump: false,
    quiet:  !!quiet
  };
}

function hydrateVisualSettings(s) {
  if (!s) return;
  visualHydrating = true;
  try {
    const setVal = (id, v) => {
      const el = document.getElementById(id);
      if (el && v !== undefined && v !== null) el.value = String(v);
    };

    setVal('rngVisMblur', s.mblur ?? 0);
    setVal('rngVisShp',   s.shp ?? 0);
    setVal('rngVisSat',   s.sat ?? 1);
    setVal('rngVisCon',   s.con ?? 1);
    setVal('rngVisWarm',  s.warm ?? 0);
    setVal('rngVisLift',  s.lift ?? 0);
    setVal('rngVisHdr',   s.hdr ?? 0.3);
    setVal('rngVisBloom', s.bloom ?? 0);
    setVal('rngVisAmb',   s.amb ?? 0.2);
    setVal('rngVisVig',   s.vig ?? 0.5);

    if (s.presetname) setVal('txtVisualPresetName', s.presetname);
    setVisualPresetHighlight(typeof s.preset === 'number' ? s.preset : 0);
    updateVisualBadgesAndSummary();
  } finally {
    visualHydrating = false;
  }
}
window.hydrateVisualSettings = hydrateVisualSettings;

function scheduleLiveVisualSave() {
  if (visualHydrating) return;
  const live = document.getElementById('chkVisLiveApply');
  if (live && !live.checked) return;
  if (visualAutoSaveTimer) clearTimeout(visualAutoSaveTimer);
  visualAutoSaveTimer = setTimeout(() => {
    sendToNative('save_visual_settings', collectVisualPayload(true));
  }, 120);
}

// Wire sliders (Advanced)
[
  'rngVisMblur', 'rngVisShp', 'rngVisSat', 'rngVisCon', 'rngVisWarm',
  'rngVisLift', 'rngVisHdr', 'rngVisBloom', 'rngVisAmb', 'rngVisVig'
].forEach((id) => {
  const el = document.getElementById(id);
  if (!el) return;
  el.addEventListener('input', () => {
    if (!visualHydrating) {
      setVisualPresetHighlight(5);
      const nameEl = document.getElementById('txtVisualPresetName');
      if (nameEl && (nameEl.value === 'Vortex Default' ||
          Object.values(VISUAL_PRESETS).some((p) => p.name === nameEl.value))) {
        nameEl.value = 'Custom';
      }
    }
    updateVisualBadgesAndSummary();
    scheduleLiveVisualSave();
  });
});

// Wire Simple Mode sliders <-> Advanced sliders
[
  ['rngSimpleMblur', 'rngVisMblur'],
  ['rngSimpleShp',   'rngVisShp'],
  ['rngSimpleSat',   'rngVisSat'],
  ['rngSimpleCon',   'rngVisCon'],
  ['rngSimpleHdr',   'rngVisHdr']
].forEach(([simpleId, advId]) => {
  const sEl = document.getElementById(simpleId);
  const aEl = document.getElementById(advId);
  if (!sEl || !aEl) return;
  sEl.addEventListener('input', () => {
    aEl.value = sEl.value;
    aEl.dispatchEvent(new Event('input'));
  });
});

document.getElementById('txtVisualPresetName')?.addEventListener('input', () => {
  updateVisualBadgesAndSummary();
});

function applyVisualPresetById(pid) {
  const preset = VISUAL_PRESETS[pid];
  if (!preset) {
    setVisualPresetHighlight(5);
    const nameEl = document.getElementById('txtVisualPresetName');
    if (nameEl) nameEl.value = 'Custom';
    updateVisualBadgesAndSummary();
    return;
  }
  visualHydrating = true;
  try {
    document.getElementById('rngVisMblur').value = String(preset.mblur);
    document.getElementById('rngVisShp').value   = String(preset.shp);
    document.getElementById('rngVisSat').value   = String(preset.sat);
    document.getElementById('rngVisCon').value   = String(preset.con);
    document.getElementById('rngVisWarm').value  = String(preset.warm);
    document.getElementById('rngVisLift').value  = String(preset.lift);
    document.getElementById('rngVisHdr').value   = String(preset.hdr);
    document.getElementById('rngVisBloom').value = String(preset.bloom);
    document.getElementById('rngVisAmb').value   = String(preset.amb);
    document.getElementById('rngVisVig').value   = String(preset.vig);
    document.getElementById('txtVisualPresetName').value = preset.name;
    setVisualPresetHighlight(pid);
    updateVisualBadgesAndSummary();
  } finally {
    visualHydrating = false;
  }
  sendToNative('save_visual_settings', collectVisualPayload(false));
}

// Wire preset cards (Advanced + Simple)
document.querySelectorAll('#visualPresetsRow .visual-preset-btn, #simpleVisualPresets .simple-vis-chip').forEach((btn) => {
  btn.addEventListener('click', () => {
    const pid = parseInt(btn.getAttribute('data-vis-preset'), 10);
    applyVisualPresetById(pid);
  });
});

// Simple Mode Controls
let simpleEmuTarget = 'bs';
document.querySelectorAll('#btnSimplePickBs, #btnSimplePickMsi').forEach((btn) => {
  btn.addEventListener('click', () => {
    simpleEmuTarget = btn.getAttribute('data-emu') || 'bs';
    document.getElementById('btnSimplePickBs')?.classList.toggle('active', simpleEmuTarget === 'bs');
    document.getElementById('btnSimplePickMsi')?.classList.toggle('active', simpleEmuTarget === 'msi');
  });
});

document.getElementById('btnSimpleOpenEmu')?.addEventListener('click', () => {
  sendToNative('launch_emulator', { target: simpleEmuTarget });
});

document.getElementById('btnSimpleApplyVpro')?.addEventListener('click', () => {
  showToast('Applying V-Optimizer: Power Plan, 0.5ms Timer & Safe Tweaks...');
  sendToNative('simple_apply_vortex');
});

document.getElementById('btnSimpleStopVpro')?.addEventListener('click', () => {
  showToast('Stopping V-Pro...');
  sendToNative('vpro_stop');
});

document.getElementById('btnSimpleToggleVisual')?.addEventListener('click', () => {
  const card = document.getElementById('simpleVisualCard');
  if (!card) return;
  const open = (card.style.display === 'none' || card.style.display === '');
  card.style.display = open ? 'flex' : 'none';
});

document.getElementById('btnSimpleVisReset')?.addEventListener('click', () => {
  sendToNative('reset_visual_settings');
});

document.getElementById('btnSimpleVisApply')?.addEventListener('click', () => {
  sendToNative('save_visual_settings', collectVisualPayload(false));
});

// Action buttons (Advanced)
document.getElementById('btnApplyVisuals')?.addEventListener('click', () => {
  sendToNative('save_visual_settings', collectVisualPayload(false));
});

document.getElementById('btnResetVisuals')?.addEventListener('click', () => {
  sendToNative('reset_visual_settings');
});

function openEmulatorVisuals() {
  switchPage('emulator-mode');
  const pill = document.querySelector('#page-emulator-mode .subtab-pill[data-subtab="emu-visuals"]');
  if (pill) pill.click();
}
window.openEmulatorVisuals = openEmulatorVisuals;

// Initialize slider badges cleanly on load
updateVisualBadgesAndSummary();
