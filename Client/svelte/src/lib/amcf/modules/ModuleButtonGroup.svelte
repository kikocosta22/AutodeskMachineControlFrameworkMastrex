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
	// "equal" distribution must share the width among the *visible* buttons only.
	// We use flex-1 (computed here, reactively) instead of the core's static
	// min-width, which is based on the total button count and therefore reserves
	// slots for buttons hidden via sync:visible.
	let isEqual = $derived.by(() => { poll.v; return module.buttondistribution === 'equal'; });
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
			// Immediate click feedback; the server ShowHint replaces this when the command finishes.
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
		if (btn.width === 'narrow') return 'w-16 shrink-0';
		if (btn.width === 'fixed') return 'w-28 shrink-0';
		return '';
	}

	// "danger" is the stop/abort style, "hero" the large gradient call-to-action (e.g. PRINT).
	function variantClass (btn: any): string {
		if (btn.variant === 'danger')
			return 'border-destructive text-destructive bg-destructive/10 hover:bg-destructive hover:text-white dark:bg-[#5a1c1c] dark:border-destructive dark:text-[#ffd7d1] dark:hover:bg-destructive dark:hover:text-white';
		if (btn.variant === 'hero')
			return 'border-0 text-white bg-gradient-to-b from-brand-bright to-brand hover:brightness-110 rounded-[18px] min-h-16 text-base font-semibold tracking-[0.1em] uppercase';
		return '';
	}

	function iconResourceURL (btn: any): string {
		return (btn.iconresource && app) ? app.getImageURL(btn.iconresource) : '';
	}
</script>

{#if visible}
	<div class="flex gap-2 w-full {isToolbar ? 'items-stretch' : ''}" style={cssstyle}>
		{#each buttons as btn (btn.uuid)}
			{#if btn.kind === 'spring'}
				<div class="flex-1 min-w-0"></div>
			{:else if btn.kind === 'spacer'}
				<div class="w-6 shrink-0"></div>
			{:else}
				{@const hasIcon = !!(btn.icon || btn.iconresource)}
				{@const isHero = btn.variant === 'hero'}
				<Button
					variant={btn.variant === 'primary' ? 'default' : 'outline'}
					style={isEqual ? '' : buttoncssstyle}
					disabled={btn.disabled}
					onclick={() => handleClick(btn)}
					class="min-h-11 rounded-xl {widthClass(btn)} {isEqual && !widthClass(btn) ? 'flex-1' : ''} {hasIcon && !isHero ? 'h-auto flex-col gap-1 py-2' : ''} {isHero ? 'h-auto gap-3' : ''} {variantClass(btn)}"
				>
					{#if btn.iconresource}
						<!-- Render the packaged SVG as a mask tinted with the button's
						     text colour (currentColor), so the icon adapts to light/dark
						     themes and to the primary/outline button variants. -->
						<span
							class="h-6 w-6 shrink-0"
							style="background-color: currentColor; -webkit-mask: url('{iconResourceURL(btn)}') no-repeat center / contain; mask: url('{iconResourceURL(btn)}') no-repeat center / contain;"
							aria-hidden="true"
						></span>
					{:else if btn.icon}
						<MdiIcon icon={btn.icon} class="h-5 w-5" />
					{/if}
					{#if btn.caption}
						<span class={isHero ? '' : 'text-xs'}>{btn.caption}</span>
					{/if}
				</Button>
			{/if}
		{/each}
	</div>
{/if}
