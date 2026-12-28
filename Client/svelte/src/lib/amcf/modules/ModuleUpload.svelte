<script lang="ts">
	import Upload from '@lucide/svelte/icons/upload';

	import { useModuleTick } from '$lib/amcf/poll.svelte';

	let { module, app }: { module: any; app: any } = $props();
	const poll = useModuleTick(() => module);

	let visible = $derived.by(() => { poll.v; return module.visible !== false; });
	let dragOver = $state(false);
	let uploading = $state(false);
	let statusMessage = $state('');
	let uploadProgress = $state(0);

	let acceptedTypes = $derived(
		module.acceptedtypes
			|| (module.uploadclass === 'image' ? '.png,.jpg'
				: module.uploadclass === 'stl' ? '.stl'
				: module.uploadclass === 'htmjob' ? '.htmjob,.htmjob.zip,.zip'
				: '.3mf')
	);
	let caption = $derived.by(() => {
		poll.v;
		const raw = (module.uploadcaption || module.caption || '').toString().trim();
		if (!raw || /select .+ upload/i.test(raw)) {
			if (module.uploadclass === 'image') return 'Upload image';
			if (module.uploadclass === 'stl') return 'Upload STL file';
			if (module.uploadclass === 'htmjob') return 'Upload HTMJOB file';
			return 'Upload 3MF file';
		}
		return raw;
	});
	let inputId = $derived(`upload-${module.uuid}`);

	function handleFiles (files: FileList | null) {
		if (!files || files.length === 0 || !app) return;
		const file = files[0];
		uploading = true;
		uploadProgress = 0;
		statusMessage = `Uploading ${file.name}...`;

		if (typeof module.state.setChosenFile === 'function')
			module.state.setChosenFile(file);
		else
			module.state.chosenFile = file;

		module.state._onProgress = (percent: number) => {
			uploadProgress = percent;
		};
		module.state._onComplete = () => {
			uploadProgress = 100;
			statusMessage = `${file.name} uploaded successfully.`;
			uploading = false;
		};
		module.state._onError = () => {
			statusMessage = `Upload failed.`;
			uploading = false;
		};

		try {
			if (module.uploadclass === 'image')
				app.performImageUpload(module.state, module.uploadsuccessevent, module.uploadfailureevent);
			else if (module.uploadclass === 'stl' || module.uploadclass === 'htmjob')
				app.performSourceUpload(module.state, module.uploadclass, module.uploadsuccessevent, module.uploadfailureevent);
			else
				app.performJobUpload(module.state, module.uploadsuccessevent, module.uploadfailureevent);
		} catch (e) {
			statusMessage = `Upload failed.`;
			uploading = false;
		}
	}

	function onDrop (e: DragEvent) {
		e.preventDefault();
		dragOver = false;
		handleFiles(e.dataTransfer?.files ?? null);
	}

	function onDragOver (e: DragEvent) {
		e.preventDefault();
		dragOver = true;
	}

	function onDragLeave () {
		dragOver = false;
	}

	function onFileInput (e: Event) {
		const target = e.target as HTMLInputElement;
		handleFiles(target.files);
		target.value = '';
	}

	function openPicker () {
		document.getElementById(inputId)?.click();
	}
</script>

{#if visible}
	<div class="w-full shrink-0">
		<div
			role="button"
			tabindex="0"
			class="relative w-full min-h-12 rounded-[14px] px-3.5 py-2.5 text-left transition-colors cursor-pointer
				{dragOver
					? 'bg-primary text-primary-foreground'
					: 'bg-gradient-to-b from-brand-bright to-brand text-white hover:brightness-110'}"
			ondrop={onDrop}
			ondragover={onDragOver}
			ondragleave={onDragLeave}
			onclick={openPicker}
			onkeydown={(e) => (e.key === 'Enter' || e.key === ' ') && openPicker()}
			aria-label={caption}
		>
			<input
				id={inputId}
				type="file"
				accept={acceptedTypes}
				class="hidden"
				onchange={onFileInput}
			/>

			{#if uploading}
				<div class="flex flex-col gap-1.5">
					<div class="flex items-center gap-2 min-w-0">
						<div class="animate-spin h-4 w-4 border-2 border-white border-t-transparent rounded-full shrink-0"></div>
						<p class="text-[13px] font-medium truncate">{statusMessage}</p>
					</div>
					<div class="h-1.5 w-full overflow-hidden rounded-full bg-white/25">
						<div
							class="h-full rounded-full bg-white transition-all duration-150"
							style={`width: ${Math.max(0, Math.min(100, uploadProgress))}%`}
						></div>
					</div>
				</div>
			{:else}
				<div class="flex items-center gap-2.5 min-w-0">
					<span class="grid place-items-center h-8 w-8 rounded-full bg-white/15 shrink-0">
						<Upload class="h-4 w-4" />
					</span>
					<div class="min-w-0 flex-1">
						<p class="text-[14px] font-semibold leading-tight truncate">{caption}</p>
						<p class="text-[11px] text-white/80 leading-tight truncate">
							{statusMessage || 'Choose a file or drop it here'}
						</p>
					</div>
				</div>
			{/if}
		</div>
	</div>
{/if}
