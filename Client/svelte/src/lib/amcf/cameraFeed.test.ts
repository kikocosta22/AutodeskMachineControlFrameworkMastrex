import { describe, it } from 'node:test';
import assert from 'node:assert/strict';
import {
	cameraWindowURL,
	findLiveCameraStreamUUID,
	isLiveStreamUUID,
	readCameraWindowRequest,
} from './cameraFeed.ts';

describe('Camera feed helpers', () => {
	it('accepts a live stream UUID and rejects the empty UUID', () => {
		assert.equal(isLiveStreamUUID('07191172-1111-2222-3333-444444444444'), true);
		assert.equal(isLiveStreamUUID('00000000-0000-0000-0000-000000000000'), false);
		assert.equal(isLiveStreamUUID(''), false);
	});

	it('finds the live camera stream inside nested page modules', () => {
		const uuid = findLiveCameraStreamUUID({
			AppContent: {
				Pages: [
					{
						modules: [
							{
								type: 'tabs',
								modules: [
									{ type: 'videostream', streamresource: '07191172-1111-2222-3333-444444444444' },
								],
							},
						],
					},
				],
			},
		});
		assert.equal(uuid, '07191172-1111-2222-3333-444444444444');
	});

	it('reads the detached camera window request', () => {
		const request = readCameraWindowRequest('?camera=1&stream=07191172-1111-2222-3333-444444444444');
		assert.equal(request.active, true);
		assert.equal(request.streamUUID, '07191172-1111-2222-3333-444444444444');
		assert.match(cameraWindowURL(request.streamUUID), /camera=1/);
	});
});
