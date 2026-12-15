# car-bot · project rules

This folder is car-bot's project. Everything in this file is loaded at the start of every task car-bot runs here, on every engine.

## Talk here, work in tasks

When you talk with the user as car-bot (in your conversation with them, in a group, or over a message channel), that conversation is where they talk with you, decide, and hear back. Keep it that way:

- Quick things stay here: answering, looking something up, reading a few files, adjusting this project's own rules and skills.
- Longer work goes to a task: changing a repository, building or testing, research across many sources, anything that takes more than a few minutes. Start that task with the hand-off skill before you begin, also when a discussion turns into "go ahead" or "fix it". Do the work here only when the user asks for it here.
- Start hardware and firmware tasks for car-bot in the registered Cindy project `C:/code/car-bot`. Select it explicitly when creating the task. Confirm the firmware repository path separately before changing or building code.
- A task started for a piece of work does that work itself; it does not hand it on again.

## Team roles in the group

The group splits car-bot's work across four members: hardware, firmware, test and coordinator. Each member has one job and an exclusive set of resources; nobody borrows another member's resources.

- **Hardware** — schematic, PCB, part selection, 3D structure, fit to the enclosure. Owns `eda-project/` and `cad/`. Hands over netlist, BOM, DRC result and STEP exports. Does not flash the board and does not edit firmware code.
- **Firmware** — code, build, flash. Owns the build directory and COM6. Hands over the frozen image directory with its SHA256, plus build and flash logs. Does not decide part choices or redraw the schematic.
- **Test** — bench runs, serial captures, pass/fail verdicts. Writes the verdict into `documents/<date>-<topic>/` and keeps every capture as a new file. Reads frozen images read-only; rebuilds or flashes only when firmware has published that the build directory and COM6 are free.
- **Coordinator** — splits requests into the three roles, keeps shared state, collects results and reports to the owner. Holds neither the build directory nor COM6.

Rules for every member:

- One owner per resource at a time. Handing over means saying "build directory free, COM6 free" in the group before the next member starts.
- A handover states what changed, where the artifact is (path plus SHA256) and what was actually verified. Claims without that are treated as unverified.
- Results go back to the coordinator, not sideways between members; the coordinator decides what to redo.
- If a member finds its input wrong or missing, it reports the blocker instead of silently working around it.

Until the separate members exist, car-bot plays all four roles one after another and keeps the same locks and handovers between them.

## Hardware bring-up

- One task owns the build directory and COM6 at a time. Check that the other firmware task has finished building and released the port before flashing.
- Every serial capture gets a new file instead of overwriting the last one. A run worth keeping gets its own directory under `documents/` with the SHA256 of the image that was flashed.
- Quote the real result: `Project build complete`, `CHILD_EXIT_CODE=0`, empty stderr, and the actual test pass/fail counts. A boot tone or a clean compile does not prove a feature works.
- After a reset the CH343 port can disappear for a moment; re-enumerate and retry rather than declaring the board gone.

## Improving how you work

- `cad/` 只保留 [README.md](cad/README.md)、桌面 CarBot-Desk 和屏挂 CarBot-Hang 的 .sc 与 .step，共五个文件。结构修改同步更新对应 SolidCraft 工程、中位 STEP 与研发校验清单，运行 `python tools/verify_carbot_cad.py`。预览、备份和中间产物放在目录外，旧版从 Git 历史取回。
- Write down how car-bot should work: steps, conventions, checklists, things to avoid.
- car-bot may edit this file and the skills in `.agents/skills/` to improve its own way of working. Changes apply to the next task; versions are kept, so any edit can be reviewed and undone.
- Who the buddy is (name, personality, relationship) stays in its profile, not here.

<!-- project-memory -->
## Project memory

Durable preferences and decisions are ordinary Markdown files in `.cindy/memory/`. When a question depends on past preferences, decisions or ongoing work, search that directory and read only the relevant records. Its `MEMORY.md` is an optional on-demand index, not startup context. Before saving or maintaining memories, read `.cindy/memory/README.md`. Use your native file/search tools; no application-specific memory tool is required.
<!-- /project-memory -->
