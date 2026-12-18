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
	let isEqual = $derived.by(() => { poll.v; return module.buttondistribution === 'equal'; });
	// Explicit wrap, or many equal buttons (valves / axis extras).
	let isWrap = $derived.by(() => {
		poll.v;
		const d = module.buttondistribution;
		if (d === 'wrap' || d === 'wrapping') return true;
		if (d === 'equal' && buttons.length > 4) return true;
		return false;
	});
	// Exactly four equal buttons → compact 2×2. NEVER use h-full here — multiple
	// 2×2 groups in one card (Machine Control) would all fill the parent and overlap.
	let isTwoByTwo = $derived(isEqual && buttons.length === 4);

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

	// Never apply server buttoncssstyle on wrap/2×2 — it often sets min-widths that force horizontal scroll.
	let applyButtonStyle = $derived(!isWrap && !isTwoByTwo);
</script>

{#if visible}
	<div
		class="w-full min-w-0 shrink-0 gap-1.5
			{isTwoByTwo
				? 'grid grid-cols-2 auto-rows-[2.25rem]'
				: isWrap
					? 'grid grid-cols-[repeat(auto-fill,minmax(6.5rem,1fr))] auto-rows-[2.25rem]'
					: 'flex flex-wrap items-stretch'}
			{isToolbar ? 'items-stretch' : ''}"
		style={cssstyle}
	>
		{#each buttons as btn (btn.uuid)}
			{#if btn.kind === 'spring'}
				{#if !isWrap && !isTwoByTwo}
					<div class="flex-1 min-w-0"></div>
				{/if}
			{:else if btn.kind === 'spacer'}
				{#if !isWrap && !isTwoByTwo}
					<div class="w-4 shrink-0"></div>
				{/if}
			{:else}
				{@const isHero = btn.variant === 'hero'}
				<Button
					variant={btn.variant === 'primary' ? 'default' : 'outline'}
					style={applyButtonStyle ? buttoncssstyle : ''}
					disabled={btn.disabled}
					onclick={() => handleClick(btn)}
					title={btn.caption || ''}
					class="rounded-lg text-[12px] px-2 inline-flex flex-row items-center justify-center gap-1 min-w-0
						{isTwoByTwo || isWrap ? 'w-full h-9' : 'min-h-9 h-9'}
						{widthClass(btn)}
						{isEqual && !isWrap && !isTwoByTwo && !widthClass(btn) ? 'flex-1 min-w-[5.5rem]' : ''}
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
						<span class="{isHero ? 'text-[13px]' : 'text-[12px] leading-tight'} truncate">{btn.caption}</span>
					{/if}
				</Button>
			{/if}
		{/each}
	</div>
{/if}
