// Writes src/content/docs/reference/settings.md from the settings table in nvse_plugin_example/settings.cpp
// (`s_settings`), where every kNVSE.ini key is declared once: the INI's comments and the in-game menu come from it
// too. Run before `astro dev` / `astro build` (package.json); the page is not committed. Anything in the table this
// script doesn't understand fails the build instead of leaving a setting out.
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const docsDir = join(dirname(fileURLToPath(import.meta.url)), '..');
const sourcePath = join(docsDir, '..', 'nvse_plugin_example', 'settings.cpp');
const outputPath = join(docsDir, 'src', 'content', 'docs', 'reference', 'settings.md');
const repoUrl = 'https://github.com/korri123/kNVSE';

const applyText = {
	Live: 'At once.',
	NewAnimations: 'For animations loaded after the change; those already loaded keep the old value.',
	RestartToEnable: 'Turning it off works at once; turning it on needs a restart.',
	Restart: 'After a restart.',
};

function fail(message) {
	throw new Error(`settings.mjs: ${message} (${sourcePath})`);
}

// C++ tokens: string literals (unescaped), numbers, identifiers, punctuation, preprocessor lines
function tokenize(text) {
	const tokens = [];
	let i = 0;
	let lineStart = true;
	while (i < text.length) {
		const c = text[i];
		if (c === '\n') {
			lineStart = true;
			i++;
		} else if (/\s/.test(c)) {
			i++;
		} else if (lineStart && c === '#') {
			const end = text.indexOf('\n', i);
			tokens.push({ type: 'directive', value: text.slice(i, end < 0 ? undefined : end).trim() });
			i = end < 0 ? text.length : end;
		} else if (text.startsWith('//', i)) {
			const end = text.indexOf('\n', i);
			i = end < 0 ? text.length : end;
		} else if (text.startsWith('R"', i)) {
			// R"delimiter(...)delimiter"
			const open = text.indexOf('(', i);
			const close = `)${text.slice(i + 2, open)}"`;
			const end = text.indexOf(close, open);
			if (end < 0) fail('unterminated raw string');
			tokens.push({ type: 'string', value: text.slice(open + 1, end) });
			i = end + close.length;
			lineStart = false;
		} else if (c === "'") {
			// character literal: '"' or '\'' must not start a string
			i += text[i + 1] === '\\' ? 4 : 3;
			lineStart = false;
		} else if (text.startsWith('/*', i)) {
			i = text.indexOf('*/', i) + 2;
		} else if (c === '"') {
			let value = '';
			i++;
			while (text[i] !== '"') {
				if (i >= text.length) fail('unterminated string');
				if (text[i] === '\\') {
					const escaped = text[i + 1];
					value += { n: '\n', t: '\t', '"': '"', '\\': '\\', "'": "'" }[escaped] ?? fail(`escape \\${escaped}`);
					i += 2;
				} else value += text[i++];
			}
			i++;
			tokens.push({ type: 'string', value });
			lineStart = false;
		} else if (/[0-9]/.test(c) || (c === '.' && /[0-9]/.test(text[i + 1]))) {
			const match = /^[0-9.]+[fF]?/.exec(text.slice(i));
			tokens.push({ type: 'number', value: Number.parseFloat(match[0]) });
			i += match[0].length;
			lineStart = false;
		} else if (/[A-Za-z_]/.test(c)) {
			const match = /^[A-Za-z_][A-Za-z0-9_]*/.exec(text.slice(i));
			tokens.push({ type: 'ident', value: match[0] });
			i += match[0].length;
			lineStart = false;
		} else {
			const punct = text.startsWith('::', i) ? '::' : c;
			tokens.push({ type: 'punct', value: punct });
			i += punct.length;
			lineStart = false;
		}
	}
	return tokens;
}

// The value of one designated initializer, from its tokens
function interpret(tokens, constants) {
	if (tokens.length > 0 && tokens.every((t) => t.type === 'string')) return tokens.map((t) => t.value).join('');
	if (tokens.length === 1 && tokens[0].type === 'number') return tokens[0].value;
	if (tokens.length === 2 && tokens[0].value === '-' && tokens[1].type === 'number') return -tokens[1].value;
	if (tokens.length === 1 && tokens[0].type === 'ident' && tokens[0].value in constants) return constants[tokens[0].value];
	if (tokens.length === 3 && tokens[0].value === 'Apply' && tokens[1].value === '::') return tokens[2].value;
	if (tokens[0]?.value === '{' && tokens.at(-1)?.value === '}') {
		const inner = tokens.slice(1, -1).filter((t) => t.value !== ',');
		if (!inner.every((t) => t.type === 'string')) fail(`list of non-strings: ${tokens.map((t) => t.value).join(' ')}`);
		return inner.map((t) => t.value);
	}
	return tokens.map((t) => t.value).join('');
}

function parseSettings(text) {
	const tokens = tokenize(text);
	const constants = {};
	for (let i = 0; i + 9 < tokens.length; i++) {
		const [a, b, name, eq, value] = tokens.slice(i, i + 5);
		if (a.value === 'constexpr' && b.value === 'auto' && eq.value === '=' && value.type === 'string')
			constants[name.value] = value.value;
		// constexpr const char* name[] = { "a", "b" }: a setting's valueNames
		const start = tokens.slice(i, i + 9).map((t) => t.value);
		if (start.slice(0, 4).join(' ') === 'constexpr const char *' && start.slice(5).join(' ') === '[ ] = {') {
			const end = tokens.findIndex((t, n) => n > i + 8 && t.value === '}');
			const items = tokens.slice(i + 9, end).filter((t) => t.value !== ',');
			if (items.every((t) => t.type === 'string')) constants[start[4]] = items.map((t) => t.value);
		}
	}

	let i = tokens.findIndex((t, n) => t.value === 's_settings' && tokens[n + 1]?.value === '[');
	if (i < 0) fail('no s_settings table');
	while (tokens[i].value !== '{') i++;
	i++;

	const settings = [];
	let debugOnly = false;
	for (;;) {
		const token = tokens[i];
		if (!token) fail('s_settings is not closed');
		if (token.type === 'directive') {
			if (/^#if\s+_DEBUG$/.test(token.value)) debugOnly = true;
			else if (token.value === '#endif') debugOnly = false;
			else fail(`unexpected ${token.value} in s_settings`);
			i++;
		} else if (token.value === ',') i++;
		else if (token.value === '}') break;
		else if (token.value === '{') {
			// One entry: .field = value, ... }
			i++;
			const entry = { debugOnly };
			while (tokens[i].value !== '}') {
				if (tokens[i].value !== '.' || tokens[i + 1].type !== 'ident' || tokens[i + 2].value !== '=')
					fail(`expected .field = near ${tokens.slice(i, i + 5).map((t) => t.value).join(' ')}`);
				const field = tokens[i + 1].value;
				i += 3;
				const valueTokens = [];
				let depth = 0;
				while (depth > 0 || (tokens[i].value !== ',' && tokens[i].value !== '}')) {
					if (tokens[i].value === '{') depth++;
					else if (tokens[i].value === '}') depth--;
					valueTokens.push(tokens[i++]);
				}
				entry[field] = interpret(valueTokens, constants);
				if (tokens[i].value === ',') i++;
			}
			i++;
			settings.push(entry);
		} else fail(`unexpected ${token.value} in s_settings`);
	}

	const keys = new Set(settings.map((s) => s.key));
	for (const s of settings) {
		for (const field of ['section', 'key', 'label', 'category', 'apply', 'summary', 'description'])
			if (typeof s[field] !== 'string' || !s[field]) fail(`${s.key ?? 'a setting'} has no ${field}`);
		if (!(s.apply in applyText)) fail(`${s.key}: unknown Apply::${s.apply}`);
		if (!/^[bifs]/.test(s.key)) fail(`${s.key}: no type letter`);
		if (s.key[0] === 's' ? typeof s.defaultText !== 'string' : typeof (s.defaultValue ?? 0) !== 'number')
			fail(`${s.key}: default of the wrong type`);
		for (const required of s.requirements ?? [])
			if (!keys.has(required)) fail(`${s.key} requires ${required}, which is not a setting`);
		if (s.valueNames !== undefined && !Array.isArray(s.valueNames)) fail(`${s.key}: valueNames ${s.valueNames} is not a list of strings`);
	}
	if (settings.length < 10) fail(`only ${settings.length} settings found`);
	return settings;
}

// Markdown text with no markup of its own; URLs become links
function md(text) {
	return text
		.split(/(https?:\/\/\S+[^\s.,;:)])/)
		.map((part, n) => (n % 2 ? `<${part}>` : part.replace(/[\\`*_[\]<>#|~]/g, '\\$&')))
		.join('');
}

function capitalize(text) {
	return text.charAt(0).toUpperCase() + text.slice(1);
}

// Settings::ShortName: without the type letter and a leading "Fix"
function shortName(key) {
	const name = key.slice(1);
	return name.length > 3 && /^fix/i.test(name) ? name.slice(3) : name;
}

function formatDefault(s) {
	if (s.key[0] === 's') return s.defaultText ? `\`${s.defaultText}\`` : '(empty)';
	const value = s.defaultValue ?? 0;
	if (s.key[0] === 'b') return value ? '`1` (on)' : '`0` (off)';
	return `\`${value}\``;
}

function render(settings) {
	const lines = [
		'---',
		'title: Settings',
		'description: Every kNVSE.ini setting, its default and what it does.',
		`editUrl: ${repoUrl}/edit/master/nvse_plugin_example/settings.cpp`,
		'sidebar:',
		'  order: 4',
		'---',
		'',
		'<!-- Generated by docs/scripts/settings.mjs from nvse_plugin_example/settings.cpp: edit the table there. -->',
		'',
		'kNVSE reads its settings from `Data\\NVSE\\Plugins\\kNVSE.ini`. The first launch creates the file with every',
		'setting at its default and a comment describing it; settings missing from an existing file are added the same',
		'way, and values already in it are left as they are.',
		'',
		'There are three ways to change a setting:',
		'',
		'- **In game:** *Settings > kNVSE* in the main menu or the pause menu. Changes are written to `kNVSE.ini` when',
		'  the menu closes.',
		'- **In `kNVSE.ini`:** edit the value while the game is closed.',
		'- **From the console or a script**, for the current session only (nothing is written to the INI):',
		'  `SetkNVSESetting "<key>" "<value>"`, `GetkNVSESetting "<key>"`, and `kNVSEToggleSetting "<key>"` for on/off',
		'  settings. They take the INI key or its short name, the key without its type letter and a leading `Fix`',
		'  (`blendSmoothing`, `overlappingBlends`).',
		'',
		'*Takes effect* says when a change applies. Settings whose requirements are off do nothing.',
		'',
	];

	const categories = [...new Set(settings.map((s) => s.category))];
	for (const category of categories) {
		lines.push(`## ${md(category)}`, '');
		for (const s of settings.filter((x) => x.category === category)) {
			const facts = [
				['Menu', md(s.label)],
				['INI', `\`[${s.section}] ${s.key}\``],
				['Short name', `\`${shortName(s.key)}\``],
				['Default', formatDefault(s)],
			];
			if (s.valueNames)
				facts.push(['Values', s.valueNames.map((name, n) => `\`${(s.min ?? 0) + n}\` ${md(name)}`).join(', ')]);
			else if (s.min !== undefined && s.max !== undefined && s.min < s.max)
				facts.push(['Range', `\`${s.min}\` to \`${s.max}\`${s.step ? `, in steps of \`${s.step}\`` : ''}`]);
			if (s.requirements?.length)
				facts.push(['Requires', s.requirements.map((r) => `[${r}](#${r.toLowerCase()})`).join(', ')]);
			facts.push(['Takes effect', applyText[s.apply]]);

			lines.push(`### ${s.key}`, '', md(s.summary), '');
			lines.push('| | |', '|---|---|', ...facts.map(([name, value]) => `| ${name} | ${value} |`), '');
			lines.push(md(capitalize(s.description)), '');
		}
	}
	return lines.join('\n');
}

const settings = parseSettings(readFileSync(sourcePath, 'utf8')).filter((s) => !s.debugOnly);
mkdirSync(dirname(outputPath), { recursive: true });
writeFileSync(outputPath, render(settings));
console.log(`settings.mjs: ${settings.length} settings -> ${outputPath}`);
