A blueprint is logic drawn as blocks. It lives in a `.gsbp` file of its own, is built from blocks and wires, and is compiled into JavaScript when it is saved and runs next to code. A profile can have both blueprints and code, and both use the same API: the profile's components, image search, toasts and the rest.

How code files are laid out and how the two call each other is in [Getting started with scripts](help:scripts). This article is about blueprints themselves: how to draw them, which blocks there are and what each one does.

## Open and make blueprints {#open}

In the logic view (**Edit logic** under **More** on the mirror window, **Edit logic…** on a profile's card, or **Logic** on the key mapping editor's top bar), the left side is **My blueprint** while a blueprint is open and the file tree while a code file is open.

- **When the profile has no logic yet**: the big button in the middle is **New blueprint**. It writes `logic.gsbp` into the profile folder and places an **On Logic Loaded** event.
- **When it has logic already**: **New** next to the left column's title lists **Blueprint** (recommended), **Blueprint function library**, **Blueprint interface**, **Code** and **Code function library**. **Blueprint** makes a profile blueprint; when `logic.gsbp` already exists it just opens it.
- **In the file tree**: while a code file is open, **+** next to the left column's title offers **Profile blueprint**, **Blueprint library**, **Component blueprint: <name>**, **Code file…** and **File…**.

| File | What it is |
|---|---|
| `logic.gsbp` | The profile blueprint: the logic of the whole profile. The load event, key events, timers, custom events, functions and state machines live here. |
| `controls/<code name>.gsbp` | A component blueprint: the logic of one component on the picture. A tap, hold, long press, turbo, swipe or multi-press component opens with its key events in place, each followed by a **Default Action**. Other components (sticks, the view, skills and so on) start with a few of their own events as faded ghost blocks: they do not run until you connect a block to them. Double-click the component in the **Components** list of the logic editor to open this file. |
| `component.gsbp` | A blueprint component: a component kept in the component library and placed on the picture. Its editable variables are its properties, and its public custom events are reachable from the component. |
| `library.gsbp` | A blueprint function library: its functions and macros are available in every blueprint of the profile. |
| `task.gsbp` | A task blueprint: a task's own logic. Its editable variables show on the right of the Tasks page as the task's settings. |
| `interfaces/<name>.gsbp` | A blueprint interface: only function signatures, implemented by component blueprints and blueprint components (see [Blueprint interfaces](help:blueprints#interfaces)). |

- A profile can have both: when `logic.gsbp` and `logic.ts` are both there, both receive their events. A file is either a blueprint or code; there is no **Blueprint / Code** switch.
- A blueprint opens on the page it was last on, at the same place and zoom.
- `.gsbp` is laid-out JSON, so it can be diffed and read by other editors; blocks keep their ids (`n12`), and places and wires are stored in the file. Breakpoints, bookmarks and each page's view are yours, kept in the data folder, and are not part of a shared profile.

## The canvas and the picker {#canvas}

| Action | How |
|---|---|
| Move the view | Drag with the middle button, or hold <kbd>Space</kbd> and drag. A touchpad's two-finger scroll works too. |
| Zoom | The wheel or <kbd>Ctrl</kbd>+wheel; or **Zoom in** and **Zoom out** at the bottom right, and the percentage button returns to 100%. |
| Fit | <kbd>Home</kbd>; with blocks selected, <kbd>F</kbd> moves the view onto them. |
| Marquee select | Drag on empty canvas; hold <kbd>Ctrl</kbd> or <kbd>Shift</kbd> to add to the selection. |
| Copy and paste | <kbd>Ctrl</kbd>+<kbd>C</kbd>, <kbd>Ctrl</kbd>+<kbd>V</kbd>, <kbd>Ctrl</kbd>+<kbd>D</kbd> for a copy; the clipboard holds blueprint JSON, so a selection can be pasted into another blueprint. |
| Delete | <kbd>Delete</kbd> or <kbd>Backspace</kbd>. |
| Select all | <kbd>Ctrl</kbd>+<kbd>A</kbd>. |
| Comment box | <kbd>C</kbd>, or **Comment box** at the bottom right, or **Add a comment box** on the canvas menu. It grows around the selected blocks; its title and colour can be changed. |
| Reroute point | Double-click a wire, or right-click it and choose **Add a reroute point**. A point appears at the bend; drag it to tidy the wire. |
| Disconnect | Select a wire and press <kbd>Delete</kbd>, or right-click it and choose **Disconnect**. |
| Arrange | **Arrange** at the bottom right (called **Tidy up** on a state machine page): each event gets a row, blocks follow the order they run in from left to right, pure blocks sit left of the block that uses them and unwired blocks go below; the zoom stays. |
| Minimap, grid | **Minimap** and **Snap to the grid** at the bottom right. |

**Place a block**: right-click an empty spot, or double-click it, to open the picker; or drag an item out of the left column.

**The picker follows the context**: drag from a pin onto empty canvas and only blocks that can connect are listed: from an execution pin, the flow, action and waiting blocks that take an execution wire; from a data pin, the blocks that can give that value. Typing in the search box matches a block's name, its title and its pin names. The list is grouped (Events, Flow, Waiting, Touch, Vision and so on); when several components of the profile contribute blocks with the same name, a **Components** folder comes first, and a click opens it.

**Insert between two blocks**:

- Drag a block that is connected to nothing onto a wire: the wire under the pointer lights up, and letting go puts the block between the two.
- Right-click a wire, choose **Insert a block here…**, then pick a block.
- Drag from an execution output that already has a wire onto empty canvas and pick a block: it goes in between, and the wire that was there stays.

The blocks after the insertion move right to make room, and the whole insertion is one undo step.

## My blueprint {#sidebar}

**My blueprint** on the left lists everything the open blueprint can use:

| Section | What is in it |
|---|---|
| Graphs | The blueprint's event graphs and state machines; a click switches to that page. Rename an event graph with <kbd>F2</kbd> and delete it with <kbd>Delete</kbd> (both are in the right-click menu too), or double-click its tab above the canvas to rename it; a blueprint keeps at least one event graph. |
| Functions | Functions of your own; dragging one onto the canvas places **Call <name>**. |
| Macros | Your macros and the macros of `library.gsbp` (marked **Library**). |
| Variables | The blueprint's variables; on a function page, that function's local variables too. Hold <kbd>Ctrl</kbd> while dragging for **Get**, <kbd>Alt</kbd> for **Set**; drop one on a pin to fill it. |
| Custom events | Events you declared; dragging one out places **Call <name>**. |
| Event Dispatchers | Dispatchers that can be bound to, unbound from and called. |
| Structures, Enums | Types you defined. |
| Interfaces | The blueprint interfaces a component blueprint or blueprint component implements. |
| Components | The profile's components: a click opens that component's own component blueprint, and expanding one shows its events, functions and properties. |
| Code | The profile's code files; a click opens the code view. |
| Bookmarks | Places you saved (see [Find, find references and bookmarks](help:blueprints#find)). |

A section with **+** at the right of its title adds to that section; right-clicking an item allows editing, renaming, deleting and finding its references. **New** next to the title makes a file (a blueprint, a blueprint function library, a blueprint interface, code, a code function library).

The tabs along the top switch between event graphs, functions, macros and state machines; inside a state machine or a collapsed graph, a breadcrumb appears under the tabs, and a click on an earlier name goes back.

## The details panel {#details}

Select a block and the right side shows its details:

- The block's title and description come first, then each of its settings. Pins wired to the block can be filled here too.
- A pin with no wire can be filled on the block itself or in the details. For positions, regions and images, a button in the details lets you click or frame on the phone's picture.
- An input only offers values of its type, or values that convert to it automatically.
- On a function or macro page with nothing selected, the details show its signature: parameters, return values, local variables and switches such as **Pure** and **Public**.
- Every change takes effect at once and is one undo step (<kbd>Ctrl</kbd>+<kbd>Z</kbd>).

## Compile status and problems {#compile}

Every change rechecks the blueprint, and the top right says **Compiled**, **N warning(s)** or **N error(s)**. A click opens **Compile results**; a click on a row jumps to that block.

- **Errors**: a blueprint with an error does not run. Common ones are a required pin with no value or wire, a component, variable, function or type that is gone, two types that do not fit, a block this version does not know, a block with execution pins inside a pure function, or an interface implementation that does not match its signature.
- **Warnings** are only warnings; the blueprint still runs. For example, both switches of **Print String** are off, or the two sides of **Value or Fallback** are clearly different types.
- Saving writes the file; a phone mirroring with this profile reloads the logic. A blueprint with an error does not run, and the log in the mirror window says so.

## Find, find references and bookmarks {#find}

- **Find**: <kbd>Ctrl</kbd>+<kbd>F</kbd>. It matches block names, values filled into pins, and variable or component names; <kbd>↑</kbd><kbd>↓</kbd> choose, Enter jumps.
- **Find references**: right-click a block and choose **Find references**, or right-click a variable, function, custom event, dispatcher, structure, enum or component in **My blueprint**. The **References** tab at the bottom lists every place; switch between **This blueprint** and **All blueprints of this profile**, and click a row to go there. Script API members such as `touch.tap` can be searched too.
- **Bookmarks**: <kbd>Ctrl</kbd>+<kbd>1</kbd> to <kbd>Ctrl</kbd>+<kbd>9</kbd> save the current page, place and zoom as a bookmark, and <kbd>1</kbd> to <kbd>9</kbd> go back to it (click the canvas first so it has the focus). Bookmarks are yours and stay out of `.gsbp`; the **Bookmarks** section on the left renames, deletes and jumps to them.

## Debugging {#debug}

1. **Start**: select **Debug** on the top bar. The logic runs on the chosen phone, and red dots mark breakpoints.
2. **Set a breakpoint**: select a block and press <kbd>F9</kbd>, or right-click and choose **Set a breakpoint**; the same menu disables it (the dot turns grey) or removes it. Pure blocks and reroute points take no breakpoints.
3. **When it stops**: the block it stopped at gets an orange ring and its pins show the values they hold. Only this run stops; other runs carry on.
4. **Step on**: <kbd>F5</kbd> **Continue**, <kbd>F10</kbd> **Step** (the next block), <kbd>F11</kbd> **Step into** (into the function this block calls), <kbd>Shift</kbd>+<kbd>F11</kbd> **Step out**, and **Stop** ends debugging.
5. **Values**: while running, a light travels along the wires a path has just taken. A pin showing “—” has not been computed yet, which is not the same as a value of 0.
6. **Look back**: **Debug record** at the bottom keeps the last 5 minutes; drag to see each step's picture and values, and **Keep this part** saves it to open again later.

On a state machine page the current state is lit while it runs, and the details panel lists each transition with its reason.

## Event graphs and events {#events}

An event graph is where logic starts: every event begins a path that runs to the right. A blueprint can have several event graphs (the tabs show which one is open).

| Event | When it runs |
|---|---|
| On Logic Loaded | Once when the logic loads; in a blueprint component (`component.gsbp`), once for each component placed on the picture. |
| On Component Ready | Once for each instance of a blueprint component, when it is ready. |
| On Task Started | Once when the task starts, in a task blueprint. |
| Key Event | When a key is pressed. Fill the key (press it to record it) and choose Pressed, Released, While held, Tap, Double tap or Long press; long press also has **Hold for**. The key can come from a variable of type Key instead, and an empty variable registers nothing and reports nothing. |
| Component Event | A component's press, release, hold, touch start, touch end and so on. In a component blueprint, leaving the component empty means this component. Both key and component events offer **When the key is pressed** in the details: run only the logic, or press as usual and then run the logic. |
| API Event | Events of the script API, such as **On Timer** (every 1000 ms), **On Speech Heard** or **On Menu Item Picked**. Its inputs are on the left, `then` on the right is the path that runs, and the outputs below carry the event's data; `subscription` is this registration's handle, which can be stored in a variable and stopped later with the object's `dispose` or `close`. |
| Custom Event | An event you declare. It can take parameters, and with **Public** turned on code can call it too; **Call <name>** anywhere starts a run, and every call gets its own. |
| Override Event | A blueprint component overriding a built-in component's event method (such as **On Pressed**): the built-in component presses first, then this runs. |

- **Default Action**: the block after a component blueprint's key event is **Default Action**, which means “press as usual”. Delete it and the key only runs the logic; put **Tap Screen** or **Touch Down** where it should press.
- **Custom events**: **+** on **Custom events** in **My blueprint** makes one; the details add parameters and set **Public**. A call waits until the event reaches its first waiting block or finishes, then moves on.
- An event can start several paths, and several paths can meet at the same block.

## Execution and data wires {#wires}

- **Execution wires** are white: drag from the arrow on a block's right to the arrow on the next block's left. Blocks run from left to right.
- **An execution output takes one wire.** Dragging from an output that already has one onto another block's execution input replaces the first (the editor says **The old wire was replaced**); dragging onto empty canvas and picking a block inserts it in between instead. To split into several paths, place a **Sequence** first.
- **An execution input takes many wires**: a Branch's Yes and No can both go to the same block, and each path runs it when it arrives.
- **Data wires** are coloured: one data output can feed many inputs; one data input takes a single wire, and a new one replaces the old.
- **Types**: the same type connects directly; types that convert get a **Convert** block inserted (see [Variables and types](help:blueprints#types)); types that do not fit refuse to connect, and the canvas says which two types they are.
- **Pure blocks** have no execution pins: they are worked out when the block using them runs, once per use.
- **A block with execution pins** leaves its outputs on the blueprint: another path or another event that reads it gets the value from its last run, and the type's default if it never ran.
- <kbd>Alt</kbd>+click a pin to disconnect all its wires; hold <kbd>Ctrl</kbd> and drag from a pin that has wires to another pin to move them there.
- Deleting a block in the middle reconnects the two sides only for a block with a single execution output; a Branch, Sequence or loop with several outputs is not reconnected, and the blocks after it stay where they are, just without a wire, so they do not run.

## Waiting and time {#waits}

A block that takes time carries a clock mark next to its title; resting the pointer on it says that this path waits here while the rest goes on. While that path waits, other paths, keys and components are unaffected.

| Block | How it waits |
|---|---|
| Delay | Waits for **Duration** (seconds). When the same Delay block is reached again while it counts down, that arrival does nothing and the first one carries on. |
| Retriggerable Delay | Waits the same way, but a second arrival restarts the countdown. |
| Wait Until | Works out **Condition** every **Interval** (100 ms by default). When true it takes `then` with **Timed out** false; when **Timeout** (0 means wait forever) runs out first it takes `then` too, with **Timed out** true. |
| Delay Until Next Frame | Waits one frame (16 ms), for a loop that does a little each frame. |

- A **Sequence** does not wait for a waiting block in one path: that path starts waiting, and the Sequence starts the next path.
- A loop does not wait either: when the body reaches a waiting block, that turn has started and the next one begins; **Done** runs once the last turn has started.
- A Timeline's **Update** is the same: it comes every 16 ms and is not waited for.
- To do something after a wait, wire the next block to the waiting block's `then`.

## Flow blocks {#flow}

| Block | What it does |
|---|---|
| Branch | True takes **Yes**, false takes **No**. |
| Sequence | Starts outputs 0, 1, 2… in order; a path that reaches a waiting block is not waited for. The details change how many outputs there are. |
| For Each Loop | Runs the body once per item of a list, giving **Item** and **Index**; **Done** runs once the last turn has started. |
| For Loop | Runs from **First** to **Last** (both included), giving **Index**. |
| While Loop | Runs the body while **Condition** is true. |
| For Each Loop (Reverse) | Walks a list from its end, with the item's real index. |
| For Each Map | Runs once per key and value of a dictionary, giving **Key** and **Value**. |
| For Each Enum | Runs once per option of an enum in order, giving **Value** and **Index**. The details choose the enum. |
| Break, Continue | Used inside a loop body. |
| Do Once | Passes the first time and not after; **Reset** starts it again. |
| Do N | Passes the first N times and not after, giving **Counter**; **Reset** counts again. |
| Flip Flop | A the first time, B the second, A again…; **Is A** says which side this run took. |
| Gate | **Enter** checks the gate: if it is open the path leaves through **Exit**, otherwise it stops; **Open**, **Close** and **Toggle** change the gate. |
| MultiGate | Each pass takes the next output; **Reset** goes back to the first. The details change how many outputs there are. |
| Select | Pure: picks one of several values by an index. The details choose whether it selects on a whole number, text or an enum; each option has an input, and **Default** is used when nothing matches. |
| Switch on Value | Takes the output matching **Value**, or **Default**. The details choose a whole number, text or an enum; for a number or text, **Cases** decides what each output compares against, and the number of outputs stays the same. |
| State Machine | Place one and double-click it to draw its states (below). |
| Fail | Ends this run with an error, whose message is the input; a task blueprint shows it on the task's card. |

**State machines**: after placing a **State Machine** block, double-click it to open its page.

- Double-click empty canvas to add a state; drag from the ring beside one state to another to add a transition; double-click a transition to write its **Reason**.
- Right-click a state to **Rename**, **Set as the start state** or **Delete**; **Add a state** and **Tidy up** are on the toolbar.
- On a state's page, **Go to State** moves to another state and **Exit State Machine** ends it; **State Entry** is where the state begins.
- While it runs the current state is lit, and the details panel lists the transitions.

## Variables and types {#variables}

**+** on **Variables** in **My blueprint** makes a variable: a name, a type, one / a list / a dictionary / a set, a starting value, a category, a description, and two switches:

- **Keep it for next time**: the starting value is what the last run left, and the next run carries on from it.
- **Change it in the property panel**: only variables of a component or a task can take this. In a component it is a setting on the property panel; in a task it is a setting on the right of the Tasks page (a number can have a minimum, a maximum and a label). With a label, the property panel shows the label rather than the variable's name.

Using one:

- Drag a variable onto the canvas and pick **Get** or **Set**; hold <kbd>Ctrl</kbd> while dragging for **Get**, <kbd>Alt</kbd> for **Set**. Drop it on a pin to fill that pin.
- Right-click an input pin and choose **Promote to variable** to make a variable from the value in it and connect it.
- Double-click a variable to change it; renaming it changes every place that uses it. A variable still in use cannot be deleted; change those places first.
- A variable belongs to one blueprint. To share between files, use a profile variable (`vars`) or a global (`globals`): profile variables are in every blueprint's **Variables** section, and a global is listed there once it has been used.
- On a function page, **Variables** lists that function's locals, which last for one call.

### Types {#types}

| Type | What it is |
|---|---|
| Switch | True or false. |
| Whole number, Decimal number | Numbers; a whole number has no fractional part. |
| Text | A piece of text. |
| Position | A point on the picture: (0, 0) is the top left, (1, 1) the bottom right. |
| Region | A box on the picture: position, width and height. |
| Image | A picture named in the vision workbench. |
| Color | `#RRGGBB`. |
| Key | A key. |
| Duration | A length of time, filled in seconds. |
| Component | A component of the profile. |
| Any | Takes anything; it becomes whatever is connected. |
| List, Dictionary, Set | A row of values, values by key, a set of distinct values; the element type is chosen too. |
| Structure, Enum | Types of your own, see [Structures and enums](help:blueprints#structs). |

**Automatic conversion**: these need no block; connecting them inserts a **Convert**:

- Whole number, decimal number, switch, position, enum, key, component → text
- Whole number, duration, text → decimal number
- Text, enum → whole number
- Text → enum (matched by option name; an unknown name gives the first option)
- Whole number, decimal number → duration
- Region → position (its centre)
- List → text

**A decimal number never becomes a whole number automatically**: place a **Convert** and set **To** to a whole number, or use **Truncate**, **Round**, **Floor** or **Ceil**, whose results are already whole numbers. **Convert** and **Truncate** cut towards zero (2.9 becomes 2, −2.9 becomes −2); **Round**, **Floor** and **Ceil** do what their names say. Text that is not a number gives 0.

### Structures and enums {#structs}

A **structure** groups typed fields. **+** on **Structures** in **My blueprint** makes one; the editor takes each field's name and type and whether it may be left out. In a blueprint, **Make <structure>** takes one input per field and gives the structure, **Break <structure>** takes one and gives one output per field, and **Set Members in <structure>** changes only the fields ticked in its details.

An **enum** is a fixed set of options. **+** on **Enums** makes one, with one option per row in the editor; renaming an option changes the places that use it.

- Every enum has one **Enum Value** block in the picker; after placing it, the details choose which option it gives.
- **Switch on Value** can switch on an enum, with one output per option, and **For Each Enum** walks the options in order.
- Compare two enum values with **Equal**.
- A variable, field or pin of an enum's type only accepts its options. An option still in use cannot be deleted, and the editor says how many places use it.

### Values that may be empty {#valid}

A picture that was not found, a dialogue that was cancelled and a component that never had a place all give empty values.

- **Is Valid** (pure): takes a value and says whether it has one.
- **Is Valid Branch** (execution): the same check with **Is Valid** and **Is Not Valid** outputs.
- **Value or Fallback** (pure): uses the value when it has one and the fallback when it is empty; with both sides of the same type, the result is that type too.

Note that a block that never ran gives its type's default, not an empty value, so **Is Valid** says yes to it. Only a value that really came out empty is empty.

## Functions, macros and collapsed graphs {#functions}

**Functions**: **+** on **Functions** in **My blueprint** makes one. Its page has a **Function Entry** and a **Return**:

- With nothing selected, the details add parameters, return values and local variables.
- **Pure** removes the execution pins, allows only pure blocks, and makes the result a value.
- **Public** lets code `import` it (see [Code and blueprints](help:blueprints#code)).
- A function may hold any block, including Delay and Find Image; a call to such a function carries the clock mark and waits for it to return. A function may have several **Return** blocks, in different branches.
- Select a connected run of blocks and right-click **Collapse into a function** to move them into a new function, leaving a call in their place.

**Macros**: **+** on **Macros** makes one. A macro differs from a function:

- It can have several execution inputs and outputs (the pins of **Macro Entry** and **Macro Exit`) and may hold waiting blocks.
- A macro is expanded where it is used; each use keeps its own state (Do Once, Gate and so on). A macro in `library.gsbp` is available to the whole profile.
- A macro needs at least one execution input and one execution output.
- Right-click **Collapse into a macro** turns a selected run of blocks into one.

**Collapsed graphs**: right-click **Collapse into a collapsed graph** turns a selection into a single block; double-click it to edit inside, and the breadcrumb under the tabs leads back out.

- A collapsed graph is not a function: it cannot be reused, and it cannot hold events.
- Right-click the block and choose **Expand the collapsed graph** to put the blocks back.

## Blueprint interfaces {#interfaces}

Components of different kinds can agree on one set of functions. A blueprint interface is that set of signatures:

1. **Make one**: **New > Blueprint interface** on the left, give it a name, and GameScrcpy creates `interfaces/<name>.gsbp`.
2. **Write the signatures**: an interface file holds only functions (an entry and a return); the details add parameters and return values.
3. **Implement**: open a component blueprint or blueprint component, press **+** on **Interfaces** and choose the interface; each function becomes a page whose signature follows the interface. When the interface's parameters change later, the implementation's signature follows the next time it opens, and wires are kept by parameter name.
4. **Call**: drag the function out of the picker's **Blueprint interfaces** group and pick a component for **Target**. An implementation runs (and is waited for if it waits); without one, the default values come out and the path carries on.
5. **Check**: **Implements <interface>** is a pure block that says whether a component implements it.

## Function libraries {#library}

Functions and macros that several blueprints need go in a library:

- **Blueprint function library**: `library.gsbp`, made with **New > Blueprint function library**; add functions and macros on its pages. In other blueprints these functions are in the picker, and once placed the block is marked **Library**.
- **Code function library**: `library.ts`, made with **New > Code function library**, which starts it with two example functions. Its `export`ed functions are in the picker and their blocks are marked **Code**; a function returning a Promise is a waiting block. As with Unreal's function specifiers, the JSDoc above a function describes its block:
  - the first sentence is the tooltip, which ends with the file the function comes from;
  - `@category Combat|Aim` puts it in the group Aim (the whole path is searched);
  - `@displayName Shoot Twice` is the block's title, `@keywords burst double` are extra search words;
  - `@pure` makes a block without execution pins (a waiting function cannot be pure);
  - `@deprecated Use Shoot instead` marks it **Deprecated** in the picker, sorts it last in its group, marks the blocks already placed beside their title, and warns with the note when the blueprint compiles.

  Saving `library.ts` updates the blocks already placed; a block whose function is gone says so.
- **Between blueprints**: public functions and custom events of other blueprints are in the picker too (functions under **Functions**, or under their category; events under **Events**), called the same way.

## Event dispatchers and delegates {#dispatchers}

An event dispatcher is a set of events that can be bound to and fired:

- **+** on **Event Dispatchers** in **My blueprint** makes one; the details add parameters and set **Public** so code can call it too.
- **Bind Event to <dispatcher>** takes a delegate on **Event**; **Unbind Event from <dispatcher>**, **Unbind All Events from <dispatcher>** and **Call <dispatcher>** unbind one, unbind all and fire.
- With nothing bound, calling it does nothing; binding the same event twice counts once; unbinding all only touches this blueprint's bindings.

A **delegate** is a function that can be passed around:

- A custom event's **Delegate** output is one.
- **Create Event <function or event>** turns a function (of this blueprint, a library, or `library.ts`) or a custom event into a delegate; the details choose the target, and a block whose target is gone reports it.
- A delegate can be stored in a variable, connected to **Set Timer by Event**, passed as an API argument, or bound to a dispatcher. A waiting function made into a delegate is waited for when the delegate is called.

## Timers {#timers}

| Block | What it does |
|---|---|
| Set Timer by Event | Calls the delegate on **Delegate** after **Time** seconds; **Looping** calls it again every **Time**; **Initial Delay** only waits before the first call, and defaults to **Time**. It gives a timer handle. |
| Clear and Invalidate Timer by Handle | Stops the timer and invalidates the handle, so clearing it again does nothing. |
| Pause Timer by Handle, Unpause Timer by Handle | Freezes the remaining time and lets it run on again. |
| Is Timer Active by Handle, Is Timer Paused by Handle | The state of a handle. |
| Is Timer Valid Handle | Whether the handle can still be used. |
| Get Timer Remaining Time by Handle, Get Timer Elapsed Time by Handle | Seconds; both give −1 for an invalid handle. |

- Timers belong to a blueprint instance: one blueprint component placed on two components has one set each.
- All timers stop when the logic stops.
- Setting a timer always starts a new one; there is no input that resets an existing handle. For “only one at a time”, store the handle in a variable and clear it before setting the next.

## Timelines {#timeline}

A timeline moves a value over time, for a swipe along a curve for instance:

1. Place a **Timeline** block in an event graph (it only works there). It comes with one float track.
2. With it selected, the details show its name, length, loop, **Play when the blueprint loads** and **Edit timeline**.
3. Double-click the block to open the timeline editor: add tracks on the left (**Float**, **Point**, **Event**) and click a track's row to select it; on the right change the track's name, add keys, set each key's value and time, and choose how values move between keys (**Linear**, **Constant**, **Cubic**); an event track fires on its keys.
4. Pins: **Play**, **Play from Start**, **Stop**, **Reverse**, **Reverse from End**, **Set New Time** (with **New Time**); outputs **Update** (every 16 ms, not waited for), **Finished**, **Time** and **Direction**. A track's own output is its value at that moment.

A timeline is identified by its name inside one blueprint, and two with the same name are an error; its settings belong to each blueprint instance.

## More blocks {#blocks}

These are all in the picker, grouped like the rest.

### Object members {#objects}

Objects the script API returns (fingers, drawings, panels, network responses, serial devices, subscriptions…) are object values in a blueprint. Drag from an object's pin onto empty canvas, or open the picker's **Objects** group, for its members:

- A block's title is `<object> · <member>`, such as `Finger · move`.
- Calling a method, reading a value, changing a value and listening to an event are four kinds of block; the **Target** pin takes the object itself.
- An empty object does not make a block fail: a method gives its return type's default, a read gives the default, and the path carries on, so it can be checked first.

For example, **Touch Down** gives a finger; `Finger · move` moves it elsewhere, and `Finger · up` lifts it.

### Make and Break {#make}

- **Make <type>** builds a value of one of the script API's plain data types (image search options, wait options, read-text options, HTTP options, panel buttons…), with one input per property. An optional property may be left empty, and then it is not written and the API uses its own default; a nested property can take another Make.
- **Break <type>** does the reverse: one output per property, with defaults for missing ones.
- **Set Members in <structure>** takes a structure of this blueprint, ticks the fields to change in its details, gives an input for each ticked field, and gives a new structure with those changed and the rest kept.
- **Make JSON** turns blueprint values into plain data the host can use: maps become plain objects, sets become arrays, structures become plain objects, and lists and nesting are handled too. It is what menu items, extension service arguments and stored values want.

For example, **Make FindOptions** (region `Boss`, similarity 0.85) goes into **Find Image**'s options; after a find, **Break FindOptions** reads the similarity back for a toast.

### Collections {#collections}

A list is `list<…>`, a dictionary `dict<text, …>` and a set `set<…>`. Most changing blocks work on the list, dictionary or set wired into **List**, so wiring a variable changes that variable.

| Group | Blocks |
|---|---|
| List | Make Array (1–16 items in its details), Get (a copy) (out of range gives the default and makes **Valid** false), Set Array Element, Length, Last Index, Is Valid Index, Contains, Find Index (−1 when missing), Add, Add Unique, Insert, Remove Index, Remove Item, Clear, Append Array, Reverse, Shuffle, Max of Array, Min of Array, Slice |
| Dictionary | Make Map (0–8 entries), Add, Remove, Find (the value and **Found**), Contains, Keys, Values, Length, Clear |
| Set | Make Set (0–8 items), Add, Remove, Contains, Union, Intersection, Difference, To Array, Length |

The element type comes from the first value connected: connect text into the first element and the whole list is treated as text.

For example, `Make Array("potion", "key")` into **Append Array** with the bag list, then **For Each Loop** to print each; or `Make Map("health", 100, "mana", 50)` into **Find** and the value into a toast.

### Points and regions {#points}

These blocks build points and boxes in picture fractions and take them apart, add them, scale them, interpolate them and measure between them. A position is x and y; a region is x, y, width and height.

| Block | What it does |
|---|---|
| Make Point, Break Point | Builds a point from x and y, or splits one. |
| Add Points, Subtract Points | Adds or subtracts two points component by component. |
| Scale Point | Multiplies x and y by one factor. |
| Lerp Points | A point between two, by a fraction. |
| Distance between Points | How far apart two points are, in picture fractions. |
| Offset Point | Moves a point by an amount. |
| Make Region, Break Region | Builds a box from x, y, width and height, or splits one. |
| Region from Corners | Makes the box that holds two corner points. |
| Region Center | The middle of a box. |
| Region Size | Its width and height. |
| Region Contains | Whether a point is inside a box. |
| Expand Region | Grows a box by an amount on every side. |
| Random Point in Region | A random point inside a box. |
| Intersect Regions | The overlap of two boxes, and **Overlaps**. |

A negative width or height is turned into a positive box; the blocks do not clamp values to 0–1, and an out-of-range value reaches image search or touch and is reported there.

For example, `Make Region(0.25, 0.25, 0.5, 0.5)` into **Region Center** and then into **Tap Screen** taps the middle of the picture.

### Math {#math}

These are all pure: no execution pins, worked out again when a value changes.

| Block | What it does |
|---|---|
| Truncate, Round, Floor, Ceil | Turns a decimal into a whole number; the result can go straight into a loop's last index, a switch's value or a whole-number variable. |
| Clamp | Keeps a number between a minimum and a maximum. |
| Lerp | A value between a and b by a fraction. |
| Map Range | Maps one range onto another; clamped by default, and **Clamped** off allows values outside it. |
| Sign, Abs | The sign, and the value without its sign. |
| Min, Max | The smallest or largest of the connected values; the details raise the count to 2–8. |
| Power, Sqrt, Exp, Log | Powers, square roots, exponentials and natural logarithms. |
| Sin (Degrees), Cos (Degrees), Tan (Degrees), Asin (Degrees), Acos (Degrees), Atan (Degrees), Atan2 (Degrees) | Angles, not radians: Sin 30 is 0.5 and Atan2(1, 1) is 45. |
| Modulo, Integer Divide | The remainder and the quotient of 7 by 2; a divisor of 0 gives 0. |
| Random Integer in Range, Random Float in Range, Random Bool | Random values; a random whole number includes both ends. |

**Expression** takes a line of mathematics and turns the variables it names into input pins. Mind that it uses radians: its `sin` is not the same as the **Sin (Degrees)** block.

### Text and printing {#text}

| Block | What it does |
|---|---|
| Append | Joins 2–8 pieces of text, A, B, C… in order. |
| Left, Right, Mid | The first few characters, the last few, or a few from a position; out-of-range takes what there is and never fails. |
| Starts With, Ends With, Contains | Tests a piece of text; **Ignore case** can be turned on in the details. |
| To Int, To Float | Text to a number; not a number gives 0, and a **Valid** output says whether it read one. |
| Digits Only | From a recognition result such as “Score: 12.30”, leaves “12.30”. |
| Pad Left | Pads to a width; filling with `0` pads with zeros. |
| Repeat | Repeats a piece of text. |
| Print String | Writes a line to the log and shows text on the phone's picture; **To Screen** and **To Log** are two switches on the block, and **Duration** says how long it stays (2 seconds by default; a duration of 0 shows nothing on screen). With both switches off the block does nothing, and the editor warns. |

For example, a recognition result “Score: 12.30” goes through **Digits Only** and **To Float**, and 12.3 can be compared or printed.

### Comparison and booleans {#compare}

| Block | What it does |
|---|---|
| Equal, Not Equal, Less Than, Less or Equal, Greater Than, Greater or Equal | Compares two values and gives a switch. Both inputs take the same type and a wrong one turns the wire red with a reason; text compares character by character, and **Ignore case** makes it case-insensitive; points, regions and colours compare for equality only. |
| Nearly Equal | Whether two numbers differ by no more than **Tolerance** (0.0001 by default). |
| In Range | Whether a number lies between a minimum and a maximum; **Include the minimum** and **Include the maximum** decide whether the ends count. |
| AND, OR, NOT, XOR, NAND, NOR | Boolean operations; AND and OR take 2 to 8 inputs, set in the details. |

For example, to fire when the key is pressed and the “aiming” variable is true, wire the key's condition (or **Is Key Held**) and the variable into AND, and AND into a Branch's condition.

### More flow {#flowmore}

The flow blocks not listed above:

- **Wait Until**, **Delay Until Next Frame** and **Fail**: see [Waiting and time](help:blueprints#waits) and [Flow blocks](help:blueprints#flow).
- **For Each Map**, **For Each Enum** and **For Each Loop (Reverse)**: see [Flow blocks](help:blueprints#flow).

### JSON literals {#json}

Values can be filled without a wire: pins of a list, set, dictionary, structure, object or any type can be written as JSON in the details panel:

- A structure: `{ "where": { "x": 0.5, "y": 0.5 }, "title": "Door" }`
- A list: `[ { "x": 0.1, "y": 0.2 } ]`
- Image search options: `{ "threshold": 0.8, "region": "bag" }`

A syntax error is shown under the box. Valid JSON of the wrong type (a similarity written as text, an unknown field in an object) is explained field by field and the file is not changed. Many **Make** blocks can be skipped this way.

## Code and blueprints {#code}

The two meet only where it is declared:

- **Code imports a blueprint**: a blueprint's public functions and custom events can be imported from code by file:

```ts title="logic.ts"
import { combo } from "./logic.gsbp";

controls.fire.onPress(() => combo(3));
```

  `./logic.gsbp`, `./library.gsbp` and `./controls/fire.gsbp` all work. On saving, the program writes type declarations for the blueprints (under `types/blueprints`, not shown in the file tree), so the code editor completes and checks them; a public waiting function returns a Promise and is awaited. A public event dispatcher is called directly (or with `emit`) to fire it; `on` adds a handler and gives a Subscription that removes it, and `off` removes one handler; handlers added in code run together with the ones bound in the blueprint.

- **A blueprint uses code**: the functions of the code function library are blocks (see [Function libraries](help:blueprints#library)). Components written in code can be placed on the picture too, and a blueprint reads their key, switch and position members.
- **Events declared in code**: as with an Unreal delegate, code declares the event and blueprints handle it.

```ts title="library.ts"
export const bossFound = createDispatcher<[name: string, level: number]>();
```

  Every blueprint then has **On Boss Found**, **Call Boss Found**, **Bind Event to Boss Found** and **Unbind Event from Boss Found** blocks. `bossFound.emit("dragon", 3)` in code runs the **On Boss Found** blocks of all blueprints; when a blueprint calls it, handlers added in code with `bossFound.on(...)` run.
- **Types declared in code**: `export enum` and data-only `export interface` or `export type X = { … }` in `library.ts` are blueprint types, like Unreal's C++ structs and enums: variables and pins can use them, structures have **Make** and **Break**, enums have their values, **Switch** and comparison, and the values are the same as in TypeScript. They are read-only in the blueprint; types that many blueprints use belong in code.
- **Methods a blueprint can override**: in a component written in code, a method whose JSDoc has `@blueprintEvent` can be overridden in a blueprint component based on it, like Unreal's BlueprintNativeEvent: a method without a return value becomes an event, one with a return value becomes a function page. **Call Parent** runs the code version when the method has a body; code calling `this.onCombo(3)` runs the blueprint's version.
- **Go to definition**: right-click a block and choose **Go to definition** (Alt+G), or double-click it. A code function opens `library.ts` at the function, a blueprint function or event opens its page, a component opens its own blueprint, and a script API block opens its reference. The top of a component blueprint shows **Parent: …**, which opens the component it is based on.
- **Both run**: with `logic.ts` and `logic.gsbp` both present, both receive their events, and profile variables and globals are shared.
- **Blueprint components**: a public custom event of `component.gsbp` is reachable as `controls.<code name>.<event name>.on(...)` in code.
