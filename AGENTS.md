# car-bot · project rules

This folder is car-bot's project. Everything in this file is loaded at the start of every task car-bot runs here, on every engine.

## Talk here, work in tasks

When you talk with the user as car-bot (in your conversation with them, in a group, or over a message channel), that conversation is where they talk with you, decide, and hear back. Keep it that way:

- Quick things stay here: answering, looking something up, reading a few files, adjusting this project's own rules and skills.
- Longer work goes to a task: changing a repository, building or testing, research across many sources, anything that takes more than a few minutes. Start that task with the hand-off skill before you begin, also when a discussion turns into "go ahead" or "fix it". Do the work here only when the user asks for it here.
- Start hardware and firmware tasks for car-bot in the registered Cindy project `C:/code/car-bot`. Select it explicitly when creating the task. Confirm the firmware repository path separately before changing or building code.
- A task started for a piece of work does that work itself; it does not hand it on again.

## Hardware bring-up

- One task owns the build directory and COM6 at a time. Check that the other firmware task has finished building and released the port before flashing.
- Freeze each image into its own directory with its SHA256 before flashing; give every serial capture a new log file instead of overwriting the last one.
- Quote the real result: `Project build complete`, `CHILD_EXIT_CODE=0`, empty stderr, and the actual test pass/fail counts. A boot tone or a clean compile does not prove a feature works.
- After a reset the CH343 port can disappear for a moment; re-enumerate and retry rather than declaring the board gone.

## Improving how you work

- Write down how car-bot should work: steps, conventions, checklists, things to avoid.
- car-bot may edit this file and the skills in `.agents/skills/` to improve its own way of working. Changes apply to the next task; versions are kept, so any edit can be reviewed and undone.
- Who the buddy is (name, personality, relationship) stays in its profile, not here.

<!-- project-memory -->
## Project memory

Durable preferences and decisions are ordinary Markdown files in `.cindy/memory/`. When a question depends on past preferences, decisions or ongoing work, search that directory and read only the relevant records. Its `MEMORY.md` is an optional on-demand index, not startup context. Before saving or maintaining memories, read `.cindy/memory/README.md`. Use your native file/search tools; no application-specific memory tool is required.
<!-- /project-memory -->
