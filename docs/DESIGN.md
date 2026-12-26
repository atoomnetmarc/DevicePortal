# Design Direction

DevicePortal serves one job: read device state and change settings on an ESP32 over a LAN. The UI follows that job. Every element earns its place by helping the user read state, change a setting, or upload firmware.

## Dials

ENERGY 1, RHYTHM 1, MOTION 1, on a scale from 1 (low) to 3 (high). Energy is how strongly the design asks for attention. Rhythm is how much the sections differ from each other. Motion is how much moves.

The interface is a tool. It uses no decorative motion, no varied section rhythm, and no visual energy beyond the state changes that carry information. The Design Read came from a layout tournament of eight studies and one anti-example. The compact shell won on density and function over form.

## Character

The interface is a compact tool, not a marketing page. It uses a persistent rail on the left, dense content on the right, and small spacing values. The rail carries the section names as text. No icons, no logo, no decorative badges.

## Identity

Each device shows its own identity. The rail title is the hostname with a small accent block, and the page title is the active section name. The accent color tints the rail top, the active section, the header line and the card tops. These tints, the faint rail gradient and the glow on the accent block are the only decoration. Each app sets its own `--accent` in `app-extra.css`, so devices are easy to tell apart.

## Theme

The theme is dark. The reason is context: this UI runs on a device that people operate next to a workbench, a rack, or a desk in low light, and it shares the visual language of the development tools used to build the firmware. Dark is a choice, not a default. Every text and background pairing meets WCAG AA at 4.5:1 for normal text and 3:1 for large text. The palette lives in [`webui/style.css`](../webui/style.css) and is checked with a contrast checker when colors change.

## Density

Spacing is small and consistent. Cards use 8px to 10px padding, grid gaps are 8px, and the content grid uses a 240px minimum column. The rail is 140px wide on desktop. No section uses large empty space. Information density is the point: a user can see status and controls without scrolling on a desktop screen.

## Layout

Desktop is the first-class target. The rail stays visible and the content fills the remaining width in a responsive grid. Below 700px the rail becomes a horizontal row at the top and the content becomes one column. Tap targets are at least 44px on narrow screens. Text reflows at 200% zoom without clipping.

## Interaction

Native elements carry the behavior. Section switching uses buttons with `role="tab"` in a `role="tablist"`, with arrow-key navigation and `aria-selected`. The login overlay is a native `dialog` that opens with `showModal()` and closes with Escape. Connection state uses `role="status"`. Focus has a visible 2px outline in the accent color. Motion respects `prefers-reduced-motion`.

## Content

Numbers come from the device. No invented statistics, no testimonials, no placeholder people. Sample values in layout studies are labeled as sample data. Copy is plain and short. No em dashes. No decorative emoji.

## App extensions

Consuming projects add tabs through `DevicePortal.registerTab()`. App tabs appear after the Device tab and before the other generic tabs. App CSS loads after `style.css` through `app-extra.css`, so overrides stay local to the app. The shell keeps the class names and CSS custom properties that app overrides use.
