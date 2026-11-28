// @ts-check
import { defineConfig } from 'astro/config';
import starlight from '@astrojs/starlight';
import starlightLinksValidator from 'starlight-links-validator';

// https://astro.build/config
export default defineConfig({
	// GitHub Pages project site: https://korri123.github.io/kNVSE/
	site: 'https://korri123.github.io',
	base: '/kNVSE',
	integrations: [
		starlight({
			title: 'kNVSE',
			description: 'xNVSE plugin for custom animations and animation fixes in Fallout: New Vegas.',
			social: [{ icon: 'github', label: 'GitHub', href: 'https://github.com/korri123/kNVSE' }],
			editLink: { baseUrl: 'https://github.com/korri123/kNVSE/edit/master/docs/' },
			// Fails the build on links to pages or headings that don't exist
			plugins: [starlightLinksValidator()],
			sidebar: [
				{ label: 'Getting started', items: [{ autogenerate: { directory: 'getting-started' } }] },
				{ label: 'Reference', items: [{ autogenerate: { directory: 'reference' } }] },
			],
		}),
	],
});
