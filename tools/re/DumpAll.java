import ghidra.app.script.GhidraScript;import ghidra.app.decompiler.*;import ghidra.program.model.listing.*;import java.io.*;
public class DumpAll extends GhidraScript{public void run() throws Exception{
 String out=getScriptArgs()[0];DecompInterface d=new DecompInterface();d.openProgram(currentProgram);
 PrintWriter p=new PrintWriter(new FileWriter(out+"/"+currentProgram.getName()+".c"));PrintWriter l=new PrintWriter(new FileWriter(out+"/"+currentProgram.getName()+".funcs.txt"));
 for(Function f:currentProgram.getFunctionManager().getFunctions(true)){
  l.println(f.getEntryPoint()+"\t"+f.getBody().getNumAddresses()+"\t"+f.getName()+"\tcallers="+f.getCallingFunctions(monitor).size());
  DecompileResults r=d.decompileFunction(f,120,monitor);p.println("//==== "+f.getEntryPoint()+" "+f.getName());
  p.println(r.decompileCompleted()?r.getDecompiledFunction().getC():"// FAILED "+r.getErrorMessage());}
 p.close();l.close();}}
