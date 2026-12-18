<script lang="ts">
	import * as Alert from '$lib/components/ui/alert/index.js';
	import CircleCheck from '@lucide/svelte/icons/circle-check';
	import AlertTriangle from '@lucide/svelte/icons/alert-triangle';
	import CircleAlert from '@lucide/svelte/icons/circle-alert';
	import Info from '@lucide/svelte/icons/info';
	import Archive from '@lucide/svelte/icons/archive';

	import { useModuleTick } from '$lib/amcf/poll.svelte';

	let { module }: { module: any } = $props();
	const poll = useModuleTick(() => module);

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let severity = $derived.by(() => { poll.v; return (module.severity || 'ok').toLowerCase(); });
	let bannerTitle = $derived.by(() => { poll.v; return module.title || ''; });
	let bannerDesc = $derived.by(() => { poll.v; return module.description || ''; });

	const iconMap: Record<string, any> = {
		ok: CircleCheck,
		warning: AlertTriangle,
		error: CircleAlert,
		info: Info,
		archive: Archive,
	};

	const variantMap: Record<string, string> = {
		ok: 'border-green-600/25 bg-green-50 text-green-800 dark:border-(--amcf-status-success-fg)/30 dark:bg-(--amcf-status-success-bg) dark:text-(--amcf-status-success-fg)',
		warning: 'border-amber-500/25 bg-amber-50 text-amber-800 dark:border-(--amcf-status-warning-fg)/30 dark:bg-(--amcf-status-warning-bg) dark:text-(--amcf-status-warning-fg)',
		error: 'border-destructive/25 bg-red-50 text-red-800 dark:border-(--amcf-status-error-fg)/30 dark:bg-(--amcf-status-error-bg) dark:text-(--amcf-status-error-fg)',
		info: 'border-blue-500/25 bg-blue-50 text-blue-800 dark:border-(--amcf-status-info-fg)/30 dark:bg-(--amcf-status-info-bg) dark:text-(--amcf-status-info-fg)',
		archive: 'border-muted-foreground/25 bg-muted text-muted-foreground',
	};

	let Icon = $derived(iconMap[severity] || Info);
	let cls = $derived(variantMap[severity] || variantMap.ok);
</script>

{#if visible}
	<Alert.Root class="py-1.5 px-2.5 gap-1 {cls} overflow-hidden shrink-0">
		<Icon class="h-3.5 w-3.5 shrink-0" />
		{#if bannerTitle}
			<Alert.Title class="text-[12px] font-semibold leading-tight truncate">{bannerTitle}</Alert.Title>
		{/if}
		{#if bannerDesc}
			<Alert.Description class="text-[11px] leading-snug line-clamp-2">{bannerDesc}</Alert.Description>
		{/if}
	</Alert.Root>
{/if}
