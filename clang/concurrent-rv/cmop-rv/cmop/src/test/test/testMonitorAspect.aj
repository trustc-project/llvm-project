
import java.util.concurrent.*;
import java.util.concurrent.locks.*;
import java.util.*;

import java.lang.ref.*;
import org.aspectj.lang.*;

aspect BaseAspect {
	pointcut notwithin() :
	!within(sun..*) &&
	!within(java..*) &&
	!within(javax..*) &&
	!within(com.sun..*) &&
	!within(org.dacapo.harness..*) &&
	!within(org.apache.commons..*) &&
	!within(org.apache.geronimo..*) &&
	!within(net.sf.cglib..*) &&
	!within(mop..*) &&
	!within(javamoprt..*) &&
	!within(rvmonitorrt..*) &&
	!within(com.runtimeverification..*);
}

public aspect testMonitorAspect implements com.runtimeverification.rvmonitor.java.rt.RVMObject {
	public testMonitorAspect(){
	}

	// Declarations for the Lock
	static ReentrantLock test_MOPLock = new ReentrantLock();
	static Condition test_MOPLock_cond = test_MOPLock.newCondition();

	pointcut MOP_CommonPointCut() : !within(com.runtimeverification.rvmonitor.java.rt.RVMObject+) && !adviceexecution() && BaseAspect.notwithin();
	pointcut HasNext_next(int* i) : (call(* next(int*)) && args(i)) && MOP_CommonPointCut();
	before (int* i) : HasNext_next(i) {
		testRuntimeMonitor.nextEvent(i);
	}

	pointcut HasNext_hasnext(int* i) : (call(* hasNext(int*)) && args(i)) && MOP_CommonPointCut();
	after (int* i) : HasNext_hasnext(i) {
		testRuntimeMonitor.hasnextEvent(i);
	}

}
