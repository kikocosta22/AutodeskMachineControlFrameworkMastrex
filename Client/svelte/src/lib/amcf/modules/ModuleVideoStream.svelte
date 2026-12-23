<script lang="ts">
	import { useModuleTick } from '$lib/amcf/poll.svelte';
	import { cameraStreamURL, isLiveStreamUUID, openCameraWindow } from '$lib/amcf/cameraFeed';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let streamUUID = $derived.by(() => {
		poll.v;
		return (module.streamresource || '').toString();
	});
	let streamURL = $derived.by(() => {
		poll.v;
		return cameraStreamURL(streamUUID, app);
	});
	let live = $derived(isLiveStreamUUID(streamUUID) && !!streamURL);
	let popupBlocked = $state(false);

	function openWindow() {
		popupBlocked = false;
		const popup = openCameraWindow(streamUUID);
		if (!popup)
			popupBlocked = true;
	}
</script>

{#if visible}
	<div class="w-full flex-1 min-h-[12rem] min-w-0 flex flex-col gap-2">
		<div class="flex-1 min-h-0 w-full flex items-center justify-center overflow-hidden rounded-md bg-black">
			{#if live}
				<img
					src={streamURL}
					alt={module.caption || 'Live camera'}
					class="max-w-full max-h-full object-contain"
				/>
			{:else}
				<div class="w-full h-48 flex items-center justify-center text-sm text-muted-foreground">
					No live camera feed.
				</div>
			{/if}
		</div>
		<div class="shrink-0 flex items-center justify-between gap-2">
			<p class="text-[12px] text-muted-foreground">
				Open a separate window to watch the camera while using the other machine pages.
			</p>
			<button
				class="shrink-0 h-8 px-3 rounded-md bg-secondary text-foreground text-[12px] font-medium hover:bg-accent disabled:opacity-50"
				onclick={openWindow}
				disabled={!live}
			>
				Open camera window
			</button>
		</div>
		{#if popupBlocked}
			<p class="text-[12px] text-amber-600">The browser blocked the camera window. Allow pop-ups for this machine screen and try again.</p>
		{/if}
	</div>
{/if}
