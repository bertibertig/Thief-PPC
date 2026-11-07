// Prints the number of functions after analysis (import sanity check).
// @category ThiefPPC

import ghidra.app.script.GhidraScript;

public class CountFunctions extends GhidraScript {
    @Override
    public void run() throws Exception {
        println("CountFunctions: " + currentProgram.getFunctionManager().getFunctionCount()
                + " functions in " + currentProgram.getName());
    }
}
