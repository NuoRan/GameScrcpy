import { combo } from "./library.gsbp";

export function start(): void {
    const result = combo(3);
    if (result.done) {
        log.info("combo finished");
    }
}
