// Decompiles every function whose code uses an address: a reference Ghidra
// knows, or the address written as a number in an instruction (texts inside
// a list that Ghidra did not mark as strings). Writes the C to a file.
// Usage (arguments after the script name):
//   -postScript DecompileRefsTo.java <0xADDRESS>... <output file>
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Function;
import ghidra.program.model.listing.Instruction;
import ghidra.program.model.listing.InstructionIterator;
import ghidra.program.model.scalar.Scalar;
import ghidra.program.model.symbol.Reference;

import java.io.PrintWriter;
import java.util.LinkedHashSet;
import java.util.Set;

public class DecompileRefsTo extends GhidraScript {
    @Override
    public void run() throws Exception {
        String[] args = getScriptArgs();
        Set<Function> functions = new LinkedHashSet<>();
        for (int i = 0; i + 1 < args.length; i++) {
            Address target = toAddr(args[i]);
            for (Reference r : getReferencesTo(target)) {
                Function f = getFunctionContaining(r.getFromAddress());
                if (f != null) {
                    functions.add(f);
                }
            }
            long value = target.getOffset();
            InstructionIterator it = currentProgram.getListing().getInstructions(true);
            while (it.hasNext()) {
                Instruction ins = it.next();
                for (int op = 0; op < ins.getNumOperands(); op++) {
                    for (Object o : ins.getOpObjects(op)) {
                        if (o instanceof Scalar && ((Scalar) o).getUnsignedValue() == value) {
                            Function f = getFunctionContaining(ins.getAddress());
                            if (f != null) {
                                functions.add(f);
                            }
                        }
                    }
                }
            }
        }
        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        try (PrintWriter out = new PrintWriter(args[args.length - 1], "UTF-8")) {
            for (Function f : functions) {
                DecompileResults r = dec.decompileFunction(f, 120, monitor);
                out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint());
                out.println(r.decompileCompleted() ? r.getDecompiledFunction().getC() : "// failed: " + r.getErrorMessage());
            }
        }
        println("DECOMPILED " + functions.size() + " functions");
    }
}
