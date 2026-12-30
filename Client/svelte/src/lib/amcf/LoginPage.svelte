<script lang="ts">
	import { onMount, tick } from 'svelte';
	import { usePollTick } from '$lib/amcf/poll.svelte';
	import { themedImageUUID } from '$lib/amcf/theme.svelte';


	let { app, onLogin }: { app: any; onLogin: () => void } = $props();
	const poll = usePollTick();

	let loginUser = $state('');
	let loginPassword = $state('');
	let rememberMe = $state(false);
	let showPassword = $state(false);
	let forgotHint = $state('');

	let appName = $derived.by(() => { poll.v; return app?.AppDefinition?.TextApplicationName || 'Mastrex'; });
	let bgUUID = $derived.by(() => { poll.v; return themedImageUUID(app?.AppDefinition?.LoginBackgroundImageUUID, app?.AppDefinition?.DarkLoginBackgroundImageUUID); });
	let logoURL = $derived('/mastrex/mastrex-logo.png');
	let bgURL = $derived(bgUUID && app ? app.getImageURL(bgUUID) : '');

	function autofocus (node: HTMLElement) { tick().then(() => node.focus()); }

	onMount(() => {
		try {
			const saved = localStorage.getItem('mastrex.loginUser');
			if (saved) {
				loginUser = saved;
				rememberMe = true;
			}
		} catch { /* ignore */ }
		tick().then(() => {
			const el = document.querySelector<HTMLInputElement>('[data-login-user]');
			el?.focus();
		});
	});

	function doLogin () {
		if (!loginUser || !loginPassword || !app) return;
		try {
			if (rememberMe) localStorage.setItem('mastrex.loginUser', loginUser);
			else localStorage.removeItem('mastrex.loginUser');
		} catch { /* ignore */ }
		app.requestLogin(loginUser, loginPassword);
		loginPassword = '';
		onLogin();
	}

	function onEnter () { if (loginUser && loginPassword) doLogin(); }
</script>

<div class="login-shell">
	{#if bgURL}
		<div class="login-photo" style="background-image: url('{bgURL}')"></div>
	{/if}
	<div class="login-wash"></div>

	<form class="login-card" onsubmit={(event) => { event.preventDefault(); doLogin(); }}>
		<img class="login-logo" src={logoURL || '/mastrex/mastrex-logo.png'} alt={appName} />
		<p class="login-title">Sign in your account</p>

		<label class="login-field">
			<span class="sr-only">User ID</span>
			<input
				data-login-user
				type="text"
				placeholder="Your ID"
				autocomplete="username"
				bind:value={loginUser}
				use:autofocus
				onkeydown={(e) => e.key === 'Enter' && onEnter()}
			/>
		</label>

		<label class="login-field login-password">
			<span class="sr-only">Password</span>
			<input
				data-login-password
				type={showPassword ? 'text' : 'password'}
				placeholder="Password"
				autocomplete="current-password"
				bind:value={loginPassword}
				onkeydown={(e) => e.key === 'Enter' && onEnter()}
			/>
			<button
				type="button"
				class="login-go"
				disabled={!loginUser || !loginPassword}
				onclick={doLogin}
				aria-label="Sign in"
			>
				→
			</button>
		</label>

		<div class="login-meta">
			<label>
				<input type="checkbox" bind:checked={rememberMe} />
				Remember me
			</label>
			<span>|</span>
			<button type="button" onclick={() => { forgotHint = 'Ask an administrator to reset your password.'; }}>
				Forgot Password
			</button>
		</div>
		{#if forgotHint}
			<p class="login-hint">{forgotHint}</p>
		{/if}
	</form>
</div>

<style>
	.login-shell {
		position: relative;
		flex: 1;
		display: grid;
		place-items: center;
		overflow: hidden;
		background: #1a1a1c;
	}
	.login-photo {
		position: absolute;
		inset: -24px;
		background-size: cover;
		background-position: center;
		filter: blur(22px) saturate(0.85);
		transform: scale(1.08);
	}
	.login-wash {
		position: absolute;
		inset: 0;
		background:
			radial-gradient(circle at 78% 28%, rgba(216, 49, 32, 0.28), transparent 34%),
			radial-gradient(circle at 18% 78%, rgba(255, 255, 255, 0.08), transparent 32%),
			linear-gradient(160deg, rgba(18, 18, 20, 0.55), rgba(12, 12, 14, 0.78));
	}
	.login-card {
		position: relative;
		width: min(340px, calc(100vw - 32px));
		padding: 34px 32px 28px;
		border-radius: 28px;
		background: #fff;
		box-shadow: 0 24px 60px rgba(0, 0, 0, 0.28);
		display: flex;
		flex-direction: column;
		align-items: stretch;
	}
	.login-logo {
		height: 28px;
		width: auto;
		max-width: 180px;
		object-fit: contain;
		margin: 0 auto 18px;
	}
	.login-title {
		margin: 0 0 22px;
		text-align: center;
		color: #8b8f96;
		font-size: 15px;
		font-weight: 500;
	}
	.login-field {
		display: block;
		border-bottom: 1px solid #d7dbe0;
		margin-bottom: 16px;
	}
	.login-field input {
		width: 100%;
		border: 0;
		outline: none;
		background: transparent;
		padding: 8px 0 10px;
		font-size: 15px;
		color: #1e1e1e;
	}
	.login-field input::placeholder { color: #c5c9d0; }
	.login-password {
		display: flex;
		align-items: center;
		gap: 8px;
	}
	.login-go {
		width: 28px;
		height: 28px;
		border-radius: 999px;
		border: 1px solid #d0d4da;
		background: #fff;
		color: #d83120;
		font-size: 16px;
		line-height: 1;
		flex-shrink: 0;
	}
	.login-go:disabled { opacity: 0.35; }
	.login-meta {
		display: flex;
		align-items: center;
		justify-content: center;
		gap: 10px;
		margin-top: 8px;
		color: #8b8f96;
		font-size: 12px;
	}
	.login-meta label {
		display: flex;
		align-items: center;
		gap: 6px;
	}
	.login-meta button {
		border: 0;
		background: none;
		color: #8b8f96;
		padding: 0;
		font-size: 12px;
	}
	.login-hint {
		margin: 10px 0 0;
		text-align: center;
		color: #d83120;
		font-size: 12px;
	}
	.sr-only {
		position: absolute;
		width: 1px;
		height: 1px;
		overflow: hidden;
		clip: rect(0 0 0 0);
	}
</style>
