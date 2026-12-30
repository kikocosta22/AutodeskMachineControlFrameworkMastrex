<script lang="ts">
	import { onMount, onDestroy } from 'svelte';
	import { Button } from '$lib/components/ui/button/index.js';
	import { ScrollArea } from '$lib/components/ui/scroll-area/index.js';
	import * as Sheet from '$lib/components/ui/sheet/index.js';
	import * as Tooltip from '$lib/components/ui/tooltip/index.js';
	import * as Dialog from '$lib/components/ui/dialog/index.js';
	import ModuleFactory from '$lib/amcf/ModuleFactory.svelte';
	import VulcanPrepare from '$lib/amcf/VulcanPrepare.svelte';
	import HomeDashboard from '$lib/amcf/HomeDashboard.svelte';
	import LoginPage from '$lib/amcf/LoginPage.svelte';
	import FirstRunPage from '$lib/amcf/FirstRunPage.svelte';
	import Snackbar from '$lib/amcf/Snackbar.svelte';
	import MdiIcon from '$lib/amcf/MdiIcon.svelte';
	import CameraWindow from '$lib/amcf/CameraWindow.svelte';
	import { findLiveCameraStreamUUID, openCameraWindow, readCameraWindowRequest } from '$lib/amcf/cameraFeed';
	import { prepareStatus, startPrepareStatusPoll, stopPrepareStatusPoll } from '$lib/amcf/prepareStatus.svelte';

	import Menu from '@lucide/svelte/icons/menu';
	import PanelLeftClose from '@lucide/svelte/icons/panel-left-close';
	import PanelLeftOpen from '@lucide/svelte/icons/panel-left-open';
	import LogOut from '@lucide/svelte/icons/log-out';
	import RefreshCw from '@lucide/svelte/icons/refresh-cw';
	import AlertTriangle from '@lucide/svelte/icons/triangle-alert';
	import Sun from '@lucide/svelte/icons/sun';
	import Moon from '@lucide/svelte/icons/moon';
	import Wifi from '@lucide/svelte/icons/wifi';
	import Video from '@lucide/svelte/icons/video';

	// @ts-ignore — core JS has no type declarations yet
	import AMCApplication from '@core/common/AMCApplication.js';
	import { applyTokens, restoreHighContrastPreference, toggleDarkMode, restoreDarkModePreference, isDarkMode } from '@core/theme/themeLoader.js';
	import { initPollTick, initModuleChanges, type PollTick } from '$lib/amcf/poll.svelte';
	import { theme, themedImageUUID } from '$lib/amcf/theme.svelte';

	const INITIAL_TICK_DELAY_MS = 1200;
	const POST_LOGIN_TICK_DELAY_MS = 800;

	let app: any = $state(null);
	let drawerOpen = $state(false);
	// Expanded rail shows captions; collapsed keeps icon + tooltip. Preference is remembered.
	let railExpanded = $state(false);
	let isLargeScreen = $state(false);
	const RAIL_PREF_KEY = 'mastrex.railExpanded';
	let cameraWindowMode = $state(false);
	let cameraWindowStream = $state('');
	let cameraPopupBlocked = $state(false);
	let online = $state(typeof navigator === 'undefined' ? true : navigator.onLine);

	const poll: PollTick = initPollTick();
	const moduleChanges = initModuleChanges();

	/*
	 * AMCApplication is a plain JS class — Svelte 5 cannot track deep
	 * property mutations on it.  Every derived value must reference poll.v
	 * so it re-evaluates whenever the application reports a change.
	 * Child components access this via usePollTick() context instead of props;
	 * module components use useModuleTick(), which also re-evaluates when the
	 * core reports a change of that module only.
	 */
	let status      = $derived.by(() => { poll.v; return app?.AppState?.currentStatus || 'initial'; });
	let menuItems   = $derived.by(() => { poll.v; return (app?.AppContent?.MenuItems || []).filter((item: any) => app.navigationItemIsVisible(item)); });
	let toolbarItems= $derived.by(() => { poll.v; return (app?.AppContent?.ToolbarItems || []).filter((item: any) => app.navigationItemIsVisible(item)); });
	let pages       = $derived.by(() => { poll.v; return [...(app?.AppContent?.Pages || [])]; });
	let dialogs     = $derived.by(() => { poll.v; return [...(app?.AppContent?.Dialogs || [])]; });
	// The active dialog is tracked as a reactive scalar (like activePage) rather than reading the
	// mutated dialogIsActive flag directly: the dialog objects keep a stable identity across poll
	// ticks, so a per-object property mutation would not re-trigger the {#each} item expressions.
	let activeDialogName = $derived.by(() => { poll.v; return (app?.AppContent?.Dialogs || []).find((d: any) => d.dialogIsActive)?.name || ''; });
	let appName     = $derived.by(() => { poll.v; return app?.AppDefinition?.TextApplicationName || 'AMCF'; });
	let copyright   = $derived.by(() => { poll.v; return app?.AppDefinition?.TextCopyRight || ''; });
	let toolbarLogoUUID = $derived.by(() => { poll.v; return themedImageUUID(app?.AppDefinition?.ToolbarLogoUUID, app?.AppDefinition?.DarkToolbarLogoUUID); });
	let menuLogoUUID = $derived.by(() => { poll.v; return themedImageUUID(app?.AppDefinition?.MenuLogoUUID, app?.AppDefinition?.DarkMenuLogoUUID); });
	let activePage  = $derived.by(() => { poll.v; return app?.AppState?.activePage || ''; });
	let activeMenuItem = $derived(menuItems.find((item: any) => item.targetpage && item.targetpage === activePage) || null);
	let userLogin   = $derived.by(() => { poll.v; return app?.userLogin?.() || ''; });
	let currentError = $derived.by(() => { poll.v; return app?.AppState?.currentError || ''; });
	let serverColors = $derived.by(() => { poll.v; return app?.AppDefinition?.Colors || {}; });
	let serverDarkColors = $derived.by(() => { poll.v; return app?.AppDefinition?.DarkColors || {}; });
	let serverDefaultTheme = $derived.by(() => { poll.v; return app?.AppDefinition?.DefaultTheme || 'light'; });

	function bumpTick () { poll.v++; }

	let mql: MediaQueryList | null = null;
	let smMql: MediaQueryList | null = null;
	let isSmallScreen = $state(false);

	function handleScreenChange (e: MediaQueryListEvent | MediaQueryList) {
		isLargeScreen = e.matches;
	}
	function handleSmallScreenChange (e: MediaQueryListEvent | MediaQueryList) {
		isSmallScreen = !e.matches;
	}

	let colorsApplied = false;

	$effect(() => {
		if (serverColors && !colorsApplied && Object.keys(serverColors).length > 0) {
			applyServerColors(serverColors, serverDarkColors);
			colorsApplied = true;

			theme.dark = restoreDarkModePreference(serverDefaultTheme);
		}
	});

	function deriveDarkVariant (hex: string): string {
		hex = hex.replace('#', '');
		if (hex.length === 3) hex = hex.split('').map(c => c + c).join('');
		let r = parseInt(hex.substring(0, 2), 16) / 255;
		let g = parseInt(hex.substring(2, 4), 16) / 255;
		let b = parseInt(hex.substring(4, 6), 16) / 255;
		const lightness = (Math.max(r, g, b) + Math.min(r, g, b)) / 2;

		if (lightness < 0.2) {
			r = 0.85 + r * 0.15;
			g = 0.85 + g * 0.15;
			b = 0.85 + b * 0.15;
		} else if (lightness > 0.8) {
			r *= 0.35;
			g *= 0.35;
			b *= 0.35;
		} else {
			const boost = 1.2;
			r = Math.min(1, r * boost);
			g = Math.min(1, g * boost);
			b = Math.min(1, b * boost);
		}

		const toHex = (v: number) => Math.round(v * 255).toString(16).padStart(2, '0');
		return `#${toHex(r)}${toHex(g)}${toHex(b)}`;
	}

	function buildColorCSS (
		selector: string,
		colors: Record<string, string>,
		derive: boolean
	): string {
		const resolve = (key: string) => colors[key] || '';
		const primary = resolve('primary');
		const secondary = resolve('secondary');
		const accent = resolve('accent');
		const error = resolve('error');
		if (!primary && !secondary && !accent && !error) return '';

		let css = `${selector} {\n`;
		if (primary) {
			css += `  --primary: ${primary};\n`;
			css += `  --ring: ${primary};\n`;
			css += `  --sidebar-primary: ${primary};\n`;
			css += `  --sidebar-ring: ${primary};\n`;
			css += `  --chart-1: ${primary};\n`;
		}
		if (secondary) css += `  --secondary: ${secondary};\n`;
		if (accent) {
			css += `  --accent: ${accent};\n`;
			css += `  --sidebar-accent: ${accent};\n`;
		}
		if (error) css += `  --destructive: ${error};\n`;
		else if (primary) css += `  --destructive: ${primary};\n`;
		css += '}\n';
		return css;
	}

	function applyServerColors (
		lightColors: Record<string, string>,
		darkColorsFromServer: Record<string, string>
	) {
		if (!lightColors) return;

		const hasDarkColors = darkColorsFromServer && Object.keys(darkColorsFromServer).length > 0;
		const darkColors: Record<string, string> = hasDarkColors
			? darkColorsFromServer
			: Object.fromEntries(
				Object.entries(lightColors).map(([k, v]) => [k, deriveDarkVariant(v)])
			);

		let styleEl = document.getElementById('amcf-server-colors') as HTMLStyleElement | null;
		if (!styleEl) {
			styleEl = document.createElement('style');
			styleEl.id = 'amcf-server-colors';
			document.head.appendChild(styleEl);
		}
		styleEl.textContent =
			buildColorCSS(':root', lightColors, false) +
			buildColorCSS('.dark', darkColors, false);

		const tokenMap: Record<string, string> = {};
		if (lightColors.primary) tokenMap['--amcf-color-primary'] = lightColors.primary;
		if (lightColors.secondary) tokenMap['--amcf-color-secondary'] = lightColors.secondary;
		if (lightColors.error) tokenMap['--amcf-color-error'] = lightColors.error;
		applyTokens(tokenMap);
	}

	function handleToggleDarkMode () {
		theme.dark = toggleDarkMode();
		// Modules that render theme colours (e.g. the layer view) re-read the theme on a tick.
		bumpTick();
	}

	onMount(() => {
		const cameraRequest = readCameraWindowRequest(window.location.search);
		cameraWindowMode = cameraRequest.active;
		cameraWindowStream = cameraRequest.streamUUID;
		if (cameraWindowMode) {
			document.title = 'Mastrex camera';
			return;
		}

		restoreHighContrastPreference();
		theme.dark = restoreDarkModePreference('system');

		try {
			const saved = localStorage.getItem(RAIL_PREF_KEY);
			if (saved === '0') railExpanded = false;
			else if (saved === '1') railExpanded = true;
		} catch { /* ignore */ }

		mql = window.matchMedia('(min-width: 1024px)');
		isLargeScreen = mql.matches;
		mql.addEventListener('change', handleScreenChange);

		smMql = window.matchMedia('(min-width: 640px)');
		isSmallScreen = !smMql.matches;
		smMql.addEventListener('change', handleSmallScreenChange);

		online = navigator.onLine;
		window.addEventListener('online', handleNetworkChange);
		window.addEventListener('offline', handleNetworkChange);

		let baseURL = '/api';
		if (import.meta.env.DEV) {
			baseURL = 'http://localhost:8869/api';
		}

		app = new AMCApplication(baseURL, bumpTick);
		// The core pushes frontend updates after login (event stream, or polling as fallback).
		app.setFrontendChangeListener((moduleUUIDs: string[] | null) => {
			if (moduleUUIDs === null) bumpTick();
			else moduleChanges.notify(moduleUUIDs);
		});
		app.retrieveConfiguration(null);

		setTimeout(bumpTick, INITIAL_TICK_DELAY_MS);
		startPrepareStatusPoll();
	});

	onDestroy(() => {
		stopPrepareStatusPoll();
		if (app) {
			app.setFrontendChangeListener(null);
			app.stopFrontendUpdates();
		}
		if (mql) mql.removeEventListener('change', handleScreenChange);
		if (smMql) smMql.removeEventListener('change', handleSmallScreenChange);
		window.removeEventListener('online', handleNetworkChange);
		window.removeEventListener('offline', handleNetworkChange);
	});

	function handleNetworkChange () {
		online = navigator.onLine;
	}

	function menuClick (item: any) {
		if (item.targetpage) app.changePage(item.targetpage);
		if (item.eventname) app.triggerUIEvent(item.eventname, item.uuid, {});
		if (!isLargeScreen) drawerOpen = false;
	}

	function toolbarClick (item: any) {
		if (item.targetpage) app.changePage(item.targetpage);
		if (item.eventname) app.triggerUIEvent(item.eventname, item.uuid, {});
	}

	function toggleSidebar () {
		if (isLargeScreen) {
			railExpanded = !railExpanded;
			try { localStorage.setItem(RAIL_PREF_KEY, railExpanded ? '1' : '0'); } catch { /* ignore */ }
		} else {
			drawerOpen = !drawerOpen;
		}
	}

	function handleOpenCameraWindow () {
		cameraPopupBlocked = false;
		const popup = openCameraWindow(findLiveCameraStreamUUID(app));
		if (!popup)
			cameraPopupBlocked = true;
	}

	function reloadPage () {
		if (app) {
			app.performLogout();
			app.setStatus('initial');
			colorsApplied = false;
			app.retrieveConfiguration(null);
			setTimeout(bumpTick, INITIAL_TICK_DELAY_MS);
		}
	}

	function isMenuActive (item: any): boolean {
		if (!item.targetpage) return false;
		return item.targetpage === activePage;
	}

	function setDialogOpen (dialog: any, open: boolean) {
		if (open) {
			app.showDialog(dialog.name);
		} else {
			dialog.dialogIsActive = false;
			bumpTick();
		}
	}
</script>

<!-- Detached camera window: stays open while the operator uses the other pages. -->
{#if cameraWindowMode}
	<CameraWindow streamUUID={cameraWindowStream} />

<!-- Loading -->
{:else if status === 'initial'}
	<div class="flex-1 flex items-center justify-center bg-white dark:bg-black">
		<div class="animate-spin h-8 w-8 border-2 border-black dark:border-white border-t-transparent dark:border-t-transparent rounded-full"></div>
	</div>

<!-- First-run setup: no user account exists yet -->
{:else if status === 'firstrun'}
	<FirstRunPage {app} onDone={() => setTimeout(bumpTick, POST_LOGIN_TICK_DELAY_MS)} />

<!-- Login -->
{:else if status === 'login'}
	<LoginPage {app} onLogin={() => setTimeout(bumpTick, POST_LOGIN_TICK_DELAY_MS)} />

<!-- Main Application -->
{:else if status === 'ready'}
	{#snippet railIcon(item: any, active: boolean)}
		<MdiIcon icon={item.icon} class="h-5 w-5 {active ? '' : 'opacity-90'}" />
	{/snippet}

	<!-- Header: brand | machine status | actions -->
	<header class="grid grid-cols-[1fr_auto_1fr] items-center gap-2 px-3 sm:px-5 lg:px-6 py-1.5 shrink-0 bg-background text-foreground border-b border-border/60">
		<div class="flex items-center gap-2 justify-self-start min-w-0">
			{#if !isLargeScreen}
				<button class="grid place-items-center h-9 w-9 rounded-lg bg-secondary text-foreground/85 hover:text-foreground" onclick={toggleSidebar} aria-label="Open menu">
					<Menu class="h-4.5 w-4.5" />
				</button>
			{/if}
			<button
				class="rounded-lg bg-white px-2 py-0.5 hover:brightness-95 transition"
				onclick={() => app.changePage(app.AppDefinition.MainPage)}
				aria-label={appName}
			>
				{#if toolbarLogoUUID}
					<img src={app.getImageURL(toolbarLogoUUID)} alt={appName} class="h-5 sm:h-6 max-w-[140px] object-contain" />
				{:else}
					<span class="text-[13px] font-semibold text-neutral-900">{appName}</span>
				{/if}
			</button>
		</div>

		<div class="flex items-center justify-center gap-1.5 justify-self-center min-w-0 text-[13px]" aria-live="polite">
			<strong class="font-medium tracking-wide truncate">MX150</strong>
			<span class="text-muted-foreground whitespace-nowrap">Preview</span>
			{#if userLogin}
				<span class="text-muted-foreground truncate hidden md:inline">&middot; {userLogin}</span>
			{/if}
			<span
				class="inline-flex items-center gap-1 rounded-full px-2 py-0.5 text-[11px] {online ? 'bg-emerald-950 text-emerald-200' : 'bg-red-950 text-red-200'}"
				title={online ? 'PC is connected to the network' : 'PC has no network connection'}
			>
				<Wifi class="h-3.5 w-3.5 shrink-0" />
				{online ? 'Wi-Fi' : 'No Wi-Fi'}
			</span>
		</div>

		<div class="flex items-center gap-1.5 justify-self-end">
			<Tooltip.Root>
				<Tooltip.Trigger>
					{#snippet child({ props })}
						<button
							{...props}
							class="grid place-items-center h-9 w-9 rounded-lg bg-secondary text-foreground/85 hover:text-foreground hover:bg-accent transition-colors"
							onclick={handleOpenCameraWindow}
							aria-label="Open camera window"
						>
							<Video class="h-4 w-4" />
						</button>
					{/snippet}
				</Tooltip.Trigger>
				<Tooltip.Content>Open camera window</Tooltip.Content>
			</Tooltip.Root>

			<Tooltip.Root>
				<Tooltip.Trigger>
					{#snippet child({ props })}
						<button
							{...props}
							class="grid place-items-center h-9 w-9 rounded-lg bg-secondary text-foreground/85 hover:text-foreground hover:bg-accent transition-colors"
							onclick={handleToggleDarkMode}
							aria-label={theme.dark ? 'Switch to light mode' : 'Switch to dark mode'}
						>
							{#if theme.dark}
								<Sun class="h-4 w-4" />
							{:else}
								<Moon class="h-4 w-4" />
							{/if}
						</button>
					{/snippet}
				</Tooltip.Trigger>
				<Tooltip.Content>{theme.dark ? 'Switch to light mode' : 'Switch to dark mode'}</Tooltip.Content>
			</Tooltip.Root>

			{#each toolbarItems as item (item.uuid)}
				<Tooltip.Root>
					<Tooltip.Trigger>
						{#snippet child({ props })}
							<button
								{...props}
								class="grid place-items-center h-9 w-9 rounded-lg bg-secondary text-foreground/85 hover:text-foreground hover:bg-accent transition-colors"
								onclick={() => toolbarClick(item)}
								aria-label={item.caption}
							>
								{#if item.icon}
									<MdiIcon icon={item.icon} class="h-4 w-4" />
								{:else}
									<span class="text-[11px]">{item.caption}</span>
								{/if}
							</button>
						{/snippet}
					</Tooltip.Trigger>
					<Tooltip.Content>{item.caption}</Tooltip.Content>
				</Tooltip.Root>
			{/each}
		</div>
	</header>

	<!-- Mobile overlay drawer -->
	{#if !isLargeScreen}
		<Sheet.Root bind:open={drawerOpen}>
			<Sheet.Content side="left" class="w-72 p-0 bg-background">
				<Sheet.Header class="p-4 border-b">
					<Sheet.Title>
						{#if menuLogoUUID}
							<img src={app.getImageURL(menuLogoUUID)} alt={appName} class="h-8 max-w-full object-contain object-left" />
						{:else}
							{appName}
						{/if}
					</Sheet.Title>
				</Sheet.Header>
				<ScrollArea class="flex-1 min-h-0">
					<nav class="flex flex-col gap-1.5 p-3">
						{#each menuItems as item (item.uuid)}
							{@const active = isMenuActive(item)}
							<button
								class="flex items-start gap-3 px-3 py-2.5 text-left rounded-2xl transition-colors
									{active ? 'bg-gradient-to-b from-brand-bright to-brand-deep text-white' : 'text-sidebar-foreground hover:text-foreground hover:bg-secondary'}"
								onclick={() => menuClick(item)}
							>
								<div class="mt-0.5 shrink-0">{@render railIcon(item, active)}</div>
								<div class="min-w-0">
									<div class="text-sm font-medium">{item.caption}</div>
									<div class="text-xs {active ? 'text-white/80' : 'text-muted-foreground'}">{item.description || ''}</div>
								</div>
							</button>
						{/each}
					</nav>
				</ScrollArea>
			</Sheet.Content>
		</Sheet.Root>
	{/if}

	<!-- Body: navigation rail + page workspace -->
	<div class="flex flex-1 min-h-0">
		{#if isLargeScreen}
			<nav
				class="shrink-0 flex flex-col min-h-0 overflow-y-auto overflow-x-hidden amcf-nav-scroll py-1.5 transition-[width] duration-200 ease-out
					{railExpanded ? 'w-[13.5rem] px-1.5 gap-0.5' : 'w-[3.75rem] items-center px-1 gap-0.5'}"
				style="--mx-nav: 40px"
				aria-label="Primary"
			>
				{#each menuItems as item (item.uuid)}
					{@const active = isMenuActive(item)}
					{#if railExpanded}
						<button
							class="flex items-center gap-2.5 px-2.5 py-1.5 text-left rounded-lg transition-colors shrink-0
								{active ? 'bg-primary text-primary-foreground shadow-sm' : 'text-sidebar-foreground hover:text-foreground hover:bg-secondary/80'}"
							onclick={() => menuClick(item)}
							aria-current={active ? 'page' : undefined}
						>
							<div class="shrink-0 grid place-items-center h-6 w-6">{@render railIcon(item, active)}</div>
							<div class="min-w-0 flex-1">
								<div class="text-[13px] font-medium leading-tight truncate" title={item.description || item.caption}>{item.caption}</div>
							</div>
						</button>
					{:else}
						<Tooltip.Root>
							<Tooltip.Trigger>
								{#snippet child({ props })}
									<button
										{...props}
										class="grid place-items-center shrink-0 rounded-2xl transition-colors
											{active ? 'bg-primary text-primary-foreground shadow-sm' : 'text-sidebar-foreground hover:text-foreground hover:bg-secondary/80'}"
										style="width: var(--mx-nav); height: var(--mx-nav)"
										onclick={() => menuClick(item)}
										aria-label={item.caption}
										aria-current={active ? 'page' : undefined}
									>
										{@render railIcon(item, active)}
									</button>
								{/snippet}
							</Tooltip.Trigger>
							<Tooltip.Content side="right" class="max-w-64">
								<div class="font-medium">{item.caption}</div>
								{#if item.description}
									<div class="text-xs opacity-80">{item.description}</div>
								{/if}
							</Tooltip.Content>
						</Tooltip.Root>
					{/if}
				{/each}

				<div class="flex-1 min-h-2"></div>
				<button
					class="grid place-items-center shrink-0 h-9 w-9 rounded-lg text-sidebar-foreground hover:text-foreground hover:bg-secondary transition-colors {railExpanded ? 'self-end mb-0.5' : 'mb-0.5'}"
					onclick={toggleSidebar}
					aria-label={railExpanded ? 'Collapse menu' : 'Expand menu'}
					title={railExpanded ? 'Collapse menu' : 'Expand menu'}
				>
					{#if railExpanded}
						<PanelLeftClose class="h-4 w-4" />
					{:else}
						<PanelLeftOpen class="h-4 w-4" />
					{/if}
				</button>
			</nav>
		{/if}

		<!-- Page content: single full-height grid pages do not page-scroll;
		     multi-module pages may scroll the workspace only. -->
		<main class="flex-1 min-w-0 min-h-0 relative">
			{#each pages as page (page.name)}
				{#if poll.v >= 0 && app.pageIsActive(page)}
					{@const modules = page.modules || []}
					{@const fillsPage = modules.length === 1}
					<div
						class="absolute inset-0 lg:right-3 p-1.5 lg:pl-0 lg:pr-2 flex flex-col gap-2
							{fillsPage || page.name === 'importbuildjob' || page.name === 'home' ? 'overflow-hidden' : 'overflow-y-auto overflow-x-hidden amcf-page-scroll'}"
					>
						{#if page.name === 'importbuildjob'}
							<div class="flex-1 min-h-0 min-w-0 flex flex-col">
								<VulcanPrepare {page} {app} />
							</div>
						{:else if page.name === 'home'}
							<div class="flex-1 min-h-0 min-w-0 flex flex-col">
								<HomeDashboard {page} {app} />
							</div>
						{:else}
							{#each modules as mod (mod.uuid)}
								<div class={fillsPage ? 'flex-1 min-h-0 min-w-0 flex flex-col' : 'shrink-0'}>
									<ModuleFactory module={mod} {app} />
								</div>
							{/each}
						{/if}
					</div>
				{/if}
			{/each}
		</main>
	</div>

	<!-- Dialogs -->
	{#each dialogs as dialog (dialog.name)}
		<Dialog.Root
			open={dialog.name === activeDialogName}
			onOpenChange={(open) => setDialogOpen(dialog, open)}
		>
			<Dialog.Content class="sm:max-w-[50vw] max-h-[80vh] overflow-hidden flex flex-col rounded-2xl bg-card">
				{#if dialog.title}
					<Dialog.Header class="shrink-0">
						<Dialog.Title>{dialog.title}</Dialog.Title>
					</Dialog.Header>
				{/if}
				<div class="flex-1 overflow-auto">
					{#each dialog.modules || [] as mod (mod.uuid)}
						<ModuleFactory module={mod} {app} />
					{/each}
				</div>
			</Dialog.Content>
		</Dialog.Root>
	{/each}

	<!-- Snackbar -->
	<Snackbar {app} />

	<!-- Compact industrial status bar -->
	<footer class="flex items-center justify-between gap-3 border-t border-border bg-panel text-foreground px-3 sm:px-5 lg:px-6 py-1 shrink-0 h-8">
		<div class="min-w-0 flex-1 flex items-baseline gap-2">
			<strong class="text-[12px] font-semibold truncate">{activeMenuItem?.caption || appName}</strong>
			<span class="text-[11px] text-muted-foreground truncate hidden sm:inline">{activePage === 'home' || activePage === 'importbuildjob' ? '' : (activeMenuItem?.description || 'Ready')}</span>
		</div>
		{#if activePage !== 'importbuildjob'}
			<span
				class="text-[11px] truncate max-w-[46%] {prepareStatus.active || prepareStatus.error ? 'text-foreground' : 'text-muted-foreground'}"
				title={prepareStatus.detail || prepareStatus.message}
			>
				{prepareStatus.message}
			</span>
		{/if}
		{#if cameraPopupBlocked}
			<span class="text-[11px] text-amber-600 shrink-0">Allow pop-ups to open the camera window.</span>
		{/if}
		{#if copyright}
			<div class="text-[11px] text-muted-foreground shrink-0">&copy; {copyright}</div>
		{/if}
	</footer>

<!-- Error -->
{:else if status === 'error'}
	<div class="flex-1 flex items-center justify-center bg-white dark:bg-black">
		<div class="bg-white dark:bg-neutral-900 border border-red-200 dark:border-red-900/50 rounded-xl p-8 text-center max-w-md shadow-lg">
			<div class="flex justify-center mb-4">
				<AlertTriangle class="h-10 w-10 text-red-500 dark:text-red-400" />
			</div>
			<h2 class="text-lg font-semibold text-neutral-900 dark:text-neutral-100 mb-2">Connection Error</h2>
			<p class="text-sm text-neutral-500 dark:text-neutral-400 mb-4">Unable to connect to the server.</p>
			{#if currentError}
				<p class="text-xs text-neutral-600 dark:text-neutral-400 bg-neutral-100 dark:bg-neutral-800 rounded-lg p-3 mb-5 text-left font-mono break-words leading-relaxed">{currentError}</p>
			{/if}
			<Button onclick={reloadPage} variant="default" class="mt-1">
				<RefreshCw class="h-4 w-4 mr-2" /> Retry connection
			</Button>
		</div>
	</div>
{/if}
