// For each descriptor address given (a property's or relation's
// sPropertyDesc), lists the functions that reference it, the functions they
// call and the data they reference, so a property can be tied to its
// creator and the structure description of its type. Output between
// THIEFPPC markers on stdout. Analysis aid only: the output describes the
// disassembled game and must not be committed.
//   tools/ghidra_headless.sh run Dromed.exe PropertySites.java 0x006a8000 ...
// @category THIEFPPC
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.*;
import ghidra.program.model.symbol.*;
import java.util.*;

public class PropertySites extends GhidraScript {
    private String describe(Function f) {
        StringBuilder calls = new StringBuilder(), data = new StringBuilder();
        Listing listing = currentProgram.getListing();
        for (Instruction i : listing.getInstructions(f.getBody(), true)) {
            for (Reference r : i.getReferencesFrom()) {
                RefType t = r.getReferenceType();
                if (t.isCall()) {
                    Function c = getFunctionAt(r.getToAddress());
                    calls.append(" ").append(i.getAddress()).append(":").append(c == null ? r.getToAddress().toString() : c.getName());
                } else if (t.isData()) {
                    data.append(" ").append(i.getAddress()).append(":").append(r.getToAddress());
                }
            }
        }
        return "calls" + calls + "\nTHIEFPPC   data" + data;
    }

    @Override
    public void run() throws Exception {
        Set<Function> done = new HashSet<>();
        for (String arg : getScriptArgs()) {
            Address a = toAddr(arg);
            for (Reference r : getReferencesTo(a)) {
                Function f = getFunctionContaining(r.getFromAddress());
                println("THIEFPPC desc " + a + " ref " + r.getFromAddress() + " in " + (f == null ? "?" : f.getEntryPoint() + " " + f.getName()));
                if (f != null && done.add(f))
                    println("THIEFPPC func " + f.getEntryPoint() + " " + f.getName() + "\nTHIEFPPC   " + describe(f));
            }
        }
    }
}
