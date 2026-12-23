<script lang="ts">
	import { getContext } from 'svelte';
	import { Button } from '$lib/components/ui/button/index.js';
	import MdiIcon from '$lib/amcf/MdiIcon.svelte';

	import { useModuleTick } from '$lib/amcf/poll.svelte';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);
	const fillFn = getContext<(() => boolean) | undefined>('amcfFill');

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let cssstyle = $derived.by(() => { poll.v; return module.cssstyle || ''; });
	let buttoncssstyle = $derived.by(() => { poll.v; return module.buttoncssstyle || ''; });
	let buttons = $derived.by(() => { poll.v; return [...(module.buttons || [])].filter((btn: any) => btn.visible !== false); });
	let isToolbar = $derived.by(() => { poll.v; return module.buttondistribution === 'toolbar'; });
	let isEqual = $derived.by(() => { poll.v; return module.buttondistribution === 'equal'; });
	let fill = $derived(fillFn ? fillFn() : false);
	// Explicit wrap, or many equal buttons (valves / axis extras).
	let isWrap = $derived.by(() => {
		poll.v;
		const d = module.buttondistribution;
		if (d === 'wrap' || d === 'wrapping') return true;
		if (d === 'equal' && buttons.length > 4) return true;
		return false;
	});
	// Exactly four equal buttons → 2×2. Fill only when the parent card allocated height;
	// Machine Control keeps several compact 2×2 groups in one scrolling card.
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
		// Hero actions stay full width even if the machine definition marks them fixed.
		if (btn.width === 'fixed' && btn.variant !== 'hero') return 'w-28 shrink-0';
		return '';
	}

	function variantClass (btn: any): string {
		if (btn.variant === 'danger')
			return 'border-destructive text-destructive bg-destructive/10 hover:bg-destructive hover:text-white dark:bg-[#5a1c1c] dark:border-destructive dark:text-[#ffd7d1] dark:hover:bg-destructive dark:hover:text-white';
		if (btn.variant === 'hero')
			return 'border-0 text-white bg-gradient-to-b from-brand-bright to-brand hover:brightness-110 rounded-[14px] text-[14px] font-semibold tracking-[0.06em] uppercase';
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
		class="w-full min-w-0 gap-2
			{fill ? 'flex-1 min-h-0 h-full' : 'shrink-0'}
			{isTwoByTwo
				? fill
					? 'grid grid-cols-2 grid-rows-2'
					: 'grid grid-cols-2 auto-rows-[2.75rem]'
				: isWrap
					? 'grid grid-cols-[repeat(auto-fill,minmax(6.5rem,1fr))] auto-rows-[2.75rem]'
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
					class="rounded-[12px] text-[13px] px-3 inline-flex flex-row items-center justify-center gap-1.5 min-w-0
						{isTwoByTwo || isWrap
							? fill
								? 'w-full h-full min-h-[52px]'
								: 'w-full h-11'
							: fill
								? 'min-h-12 h-12 w-full'
								: 'min-h-11 h-11'}
						{widthClass(btn)}
						{isEqual && !isWrap && !isTwoByTwo && !widthClass(btn) ? 'flex-1 min-w-[5.5rem]' : ''}
						{isHero ? (fill ? 'h-12 min-h-12 py-2 w-full' : 'h-12 min-h-12 py-2') : ''}
						{variantClass(btn)}"
				>
					{#if btn.iconresource}
						<span
							class="{fill || isHero ? 'h-[18px] w-[18px]' : 'h-4 w-4'} shrink-0"
							style="background-color: currentColor; -webkit-mask: url('{iconResourceURL(btn)}') no-repeat center / contain; mask: url('{iconResourceURL(btn)}') no-repeat center / contain;"
							aria-hidden="true"
						></span>
					{:else if btn.icon}
						<MdiIcon icon={btn.icon} class="{fill || isHero ? 'h-[18px] w-[18px]' : 'h-4 w-4'} shrink-0" />
					{/if}
					{#if btn.caption}
						<span class="{isHero ? 'text-[14px]' : fill ? 'text-[14px] font-medium leading-tight' : 'text-[13px] leading-tight'} truncate">{btn.caption}</span>
					{/if}
				</Button>
			{/if}
		{/each}
	</div>
{/if}
