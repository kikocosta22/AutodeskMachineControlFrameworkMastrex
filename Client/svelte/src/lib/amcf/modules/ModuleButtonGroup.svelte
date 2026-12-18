<script lang="ts">
	import { Button } from '$lib/components/ui/button/index.js';
	import MdiIcon from '$lib/amcf/MdiIcon.svelte';

	import { useModuleTick } from '$lib/amcf/poll.svelte';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let cssstyle = $derived.by(() => { poll.v; return module.cssstyle || ''; });
	let buttoncssstyle = $derived.by(() => { poll.v; return module.buttoncssstyle || ''; });
	let buttons = $derived.by(() => { poll.v; return [...(module.buttons || [])].filter((btn: any) => btn.visible !== false); });
	let isToolbar = $derived.by(() => { poll.v; return module.buttondistribution === 'toolbar'; });
	// "equal" shares width among visible buttons; "wrap" lays out a wrapping control grid
	// for valves/axes so panels never need horizontal scroll.
	let isEqual = $derived.by(() => { poll.v; return module.buttondistribution === 'equal'; });
	// Prefer explicit wrap; also wrap equal groups with many buttons so Machine Control
	// never needs a server-side "wrap" distribution (DevPackage servers may not support it).
	let isWrap = $derived.by(() => {
		poll.v;
		const d = module.buttondistribution;
		if (d === 'wrap' || d === 'wrapping') return true;
		if (d === 'equal' && buttons.length >= 4) return true;
		return false;
	});
	// Home Machine Controls: force a compact 2×2 when exactly four equal buttons.
	let isTwoByTwo = $derived(isEqual && buttons.length === 4);
	// Prevent double-clicks from queuing a second PLC command while the first is still running
	// (that used to show a false "PLC is busy" error while the machine was already moving).
	let lockedUntil = $state(0);
	let lockedUuid = $state('');

	function handleClick (btn: any) {
		if (!app) return;
		const now = Date.now();
		if (btn.event && lockedUuid === btn.uuid && now < lockedUntil) {
			if (app.showSnackBar)
				app.showSnackBar('Please wait — command still running…', 2000, 'warning');
			return;
		}
		if (btn.event) {
			lockedUuid = btn.uuid;
			lockedUntil = now + 4000;
			const label = (btn.caption || 'Command').toString();
			if (app.showSnackBar)
				app.showSnackBar(`Sending: ${label}…`, 2500, 'info');
			const formvalues = (btn.eventformvalues && app.assembleFormValues)
				? app.assembleFormValues(btn.eventformvalues)
				: {};
			app.triggerUIEvent(btn.event, btn.uuid, formvalues);
		}
		if (btn.targetpage)
			app.changePage(btn.targetpage);
	}

	function widthClass (btn: any): string {
		if (btn.width === 'narrow') return 'w-14 shrink-0';
		if (btn.width === 'fixed') return 'w-28 shrink-0';
		return '';
	}

	// "danger" = stop/abort; "hero" = primary CTA (kept compact for HMI density).
	function variantClass (btn: any): string {
		if (btn.variant === 'danger')
			return 'border-destructive text-destructive bg-destructive/10 hover:bg-destructive hover:text-white dark:bg-[#5a1c1c] dark:border-destructive dark:text-[#ffd7d1] dark:hover:bg-destructive dark:hover:text-white';
		if (btn.variant === 'hero')
			return 'border-0 text-white bg-gradient-to-b from-brand-bright to-brand hover:brightness-110 rounded-lg text-[13px] font-semibold tracking-[0.06em] uppercase';
		return '';
	}

	function iconResourceURL (btn: any): string {
		return (btn.iconresource && app) ? app.getImageURL(btn.iconresource) : '';
	}
</script>

{#if visible}
	<div
		class="w-full min-w-0 gap-1.5 h-full
			{isTwoByTwo ? 'grid grid-cols-2 grid-rows-2' : isWrap ? 'grid grid-cols-[repeat(auto-fill,minmax(9.5rem,1fr))]' : 'flex flex-wrap'}
			{isToolbar ? 'items-stretch' : 'items-stretch'}"
		style={cssstyle}
	>
		{#each buttons as btn (btn.uuid)}
			{#if btn.kind === 'spring'}
				{#if !isWrap}
					<div class="flex-1 min-w-0"></div>
				{/if}
			{:else if btn.kind === 'spacer'}
				{#if !isWrap}
					<div class="w-4 shrink-0"></div>
				{/if}
			{:else}
				{@const hasIcon = !!(btn.icon || btn.iconresource)}
				{@const isHero = btn.variant === 'hero'}
				<Button
					variant={btn.variant === 'primary' ? 'default' : 'outline'}
					style={isEqual && !isWrap ? '' : buttoncssstyle}
					disabled={btn.disabled}
					onclick={() => handleClick(btn)}
					class="min-h-9 h-9 rounded-lg text-[13px] px-2.5 inline-flex flex-row items-center justify-center gap-1.5
						{widthClass(btn)}
						{isEqual && !isWrap && !isTwoByTwo && !widthClass(btn) ? 'flex-1 min-w-[5.5rem]' : ''}
						{isWrap || isTwoByTwo ? 'w-full h-full min-h-10' : ''}
						{isHero ? 'h-auto min-h-10 py-2' : ''}
						{variantClass(btn)}"
				>
					{#if btn.iconresource}
						<span
							class="h-4 w-4 shrink-0"
							style="background-color: currentColor; -webkit-mask: url('{iconResourceURL(btn)}') no-repeat center / contain; mask: url('{iconResourceURL(btn)}') no-repeat center / contain;"
							aria-hidden="true"
						></span>
					{:else if btn.icon}
						<MdiIcon icon={btn.icon} class="h-4 w-4 shrink-0" />
					{/if}
					{#if btn.caption}
						<span class="{isHero ? 'text-[13px]' : 'text-[12px] leading-tight'} truncate max-w-full">{btn.caption}</span>
					{/if}
				</Button>
			{/if}
		{/each}
	</div>
{/if}
