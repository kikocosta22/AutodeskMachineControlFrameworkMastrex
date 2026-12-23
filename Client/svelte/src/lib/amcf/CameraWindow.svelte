<script lang="ts">
	import { cameraStreamURL, isLiveStreamUUID } from '$lib/amcf/cameraFeed';

	let { streamUUID }: { streamUUID: string } = $props();
	let failed = $state(false);
	let streamURL = $derived(cameraStreamURL(streamUUID));
	let live = $derived(isLiveStreamUUID(streamUUID) && !!streamURL && !failed);
</script>

<div class="h-full w-full flex flex-col bg-black text-white">
	<header class="shrink-0 flex items-center justify-between px-4 py-2 bg-neutral-950 border-b border-white/10">
		<div>
			<div class="text-sm font-medium">Live camera</div>
			<div class="text-[11px] text-white/60">Machine camera on this PC</div>
		</div>
		<button
			class="text-[12px] px-2.5 py-1 rounded-md bg-white/10 hover:bg-white/15"
			onclick={() => window.close()}
		>
			Close
		</button>
	</header>
	<div class="flex-1 min-h-0 flex items-center justify-center p-2">
		{#if live}
			<img
				src={streamURL}
				alt="Live camera"
				class="max-w-full max-h-full object-contain"
				onerror={() => { failed = true; }}
			/>
		{:else}
			<div class="max-w-md text-center text-sm text-white/75 px-6">
				Camera feed unavailable. Open the camera window again from the machine screen.
			</div>
		{/if}
	</div>
</div>
