<script lang="ts">
	import { useModuleTick } from '$lib/amcf/poll.svelte';
	import { themedImageUUID } from '$lib/amcf/theme.svelte';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let imageURL = $derived.by(() => {
		poll.v;
		const uuid = themedImageUUID(module.imageresource, module.dark_imageresource);
		if (!uuid || !app) return '';
		return app.getImageURL(uuid);
	});
	let maxheight = $derived.by(() => { poll.v; return module.maxheight || 0; });
	let aspectratio = $derived.by(() => { poll.v; return module.aspectratio || ''; });
</script>

{#if visible && imageURL}
	<!-- Compact preview: capped height, object-contain, no forced fill of the card. -->
	<div class="w-full shrink-0 flex justify-center items-center overflow-hidden py-1">
		<img
			src={imageURL}
			alt=""
			class="object-contain max-w-full rounded-md"
			style="width: auto; height: auto; max-height: {maxheight > 0 ? `${maxheight}px` : '140px'};{aspectratio ? ` aspect-ratio: ${aspectratio};` : ''}"
		/>
	</div>
{/if}
