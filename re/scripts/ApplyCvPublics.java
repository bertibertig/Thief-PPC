// Pre-analysis script: creates a function with its CodeView public name at
// every address of re/ghidra/cv_publics.txt (written by tools/cv4_symbols.py
// from the executable's own debug info), so the auto-analysis starts from
// the original's function boundaries and the demangler names them.
// @category ThiefPPC

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.symbol.SourceType;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;

public class ApplyCvPublics extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        File list = new File(args.length > 0 ? args[0] : "re/ghidra/cv_publics.txt");
        int labels = 0, funcs = 0;
        try (BufferedReader r = new BufferedReader(new FileReader(list))) {
            String line;
            while ((line = r.readLine()) != null) {
                int sp = line.indexOf(' ');
                if (sp < 0) continue;
                Address a = toAddr(Long.parseLong(line.substring(0, sp), 16));
                String name = line.substring(sp + 1);
                try {
                    createLabel(a, name, true, SourceType.IMPORTED);
                    labels++;
                } catch (Exception e) {
                    // Names Ghidra refuses stay unnamed; the address is still a function.
                }
                if (getFunctionAt(a) == null) {
                    disassemble(a);
                    if (createFunction(a, null) != null) funcs++;
                }
            }
        }
        println("ApplyCvPublics: " + labels + " labels, " + funcs + " functions");
    }
}
