// Copyright (c) 2002-2014 JavaMOP Team. All Rights Reserved.
package javamop.parser.ast.visitor;

import javamop.parser.ast.aspectj.*;
import javamop.parser.ast.expr.NameExpr;
import javamop.parser.ast.mopspec.EventDefinition;
import javamop.parser.ast.mopspec.MOPParameter;
import javamop.parser.ast.mopspec.MOPParameters;

/**
 * @author Qingzhou Luo
 */

public class RVDumpVisitor extends DumpVisitor {

	@Override
	public void visit(EventDefinition e, Object arg) {
		if (e.isCreationEvent()) {
			printer.print("creation ");
		} else if (e.isBlockingEvent()) {
			printer.print("blocking ");
		} else if (e.isStaticEvent()) {
			printer.print("static ");
		}
		printer.print("event " + e.getId());
		// linjus: I fixed this.
		// The following is wrong. First of all, it is unnatural that a dump visitor has a side-effect.
		// Second, modifying 'parameters' is fine when .rvm files are generated, because this is the first
		// step. However, during the second pass, for creating .aj files, these added parameters will result
		// in duplicated parameters.
//		MOPParameters parameters = e.getParameters();
		MOPParameters parameters = new MOPParameters(e.getParameters());

		if (e.hasReturning()) {
			parameters.addAll(e.getRetVal().toList());
		}
		if (e.hasThrowing()) {
			parameters.addAll(e.getThrowVal().toList());
		}
		if (e.has__STATICSIG()) {
			TypePattern type = new BaseTypePattern(0, 0, "org.aspectj.lang.Signature");
			MOPParameter param = new MOPParameter(0, 0, type, "staticsig");
			parameters.add(param);
		}
		//System.out.println(parameters.toString());
		if (parameters.size() != 0) {
			printer.print("(");
			printer.print(parameters.parameterDeclString());
			printer.print(")");
		} else
			printNullParameters();

		if (e.getCondition() != null && e.getCondition().length() > 0) {
			String condition = e.getCondition();
			if (condition.indexOf("TARGET.") != -1) {
				condition = condition.replace("TARGET.", "TARGET->");
			}

			if (condition.indexOf("Current_Thread") != -1) {
				condition = condition.replace("Current_Thread", "static_cast<long>(pthread_self())");
			}

			printer.print("{\n");
			printer.print("if ( ! (" + condition + ") ) {\n");
			printer.print("return ;\n");
			printer.print("}\n");
		}
		if(e.getThreadBlockedVar()!=null)
			for (int i = 0; i < e.getThreadBlockedVar().size(); i++)
			{
				printer.print("{\n");
				boolean flag=false;
				CombinedPointCut pointcuts=(CombinedPointCut)e.getPointCut();
				for(int j=0;j<pointcuts.getPointcuts().size();j++)
				{
					if(pointcuts.getPointcuts().get(j).toString().indexOf(e.getThreadBlockedVar().get(i))!=-1)
					{
						if(pointcuts.getPointcuts().get(j) instanceof NotPointCut)
							flag=true;
						break;
					}
				}
				if(flag) {
					printer.print("if(__RVC_holdLock(" + e.getThreadBlockedVar().get(i) + ")){\n");
				}
				else
					printer.print("if(!__RVC_holdLock("+e.getThreadBlockedVar().get(i)+")){\n");
				printer.print("return;\n}\n");
			}
		if(e.getThreadVar()!="")
		{
			printer.print("{\n");
			printer.print("monitor->"+e.getThreadVar()+"=static_cast<long>(pthread_self());\n");
		}
		if (e.getAction() != null) {
// 			printer.print("{}");
			printer.print(e.getAction());
// 			e.getAction().accept(this, arg);
		}


		printer.printLn();
		if(e.getThreadVar()!="")
		{
			printer.print("}\n");
		}
		if (e.getCondition() != null && e.getCondition().length() > 0) {
			printer.print("}\n");
		}
		if(e.getThreadBlockedVar()!=null)
			if (e.getThreadBlockedVar().size()!=0 ) {
				printer.print("}\n");
			}
	}

	@Override
	public void visit(NameExpr n, Object arg) {
		String name = n.getName();
		if (name.equals("__STATICSIG"))
			name = "staticsig";
		printer.print(name);
	}
}
