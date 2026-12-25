
import java.util.concurrent.*;
import java.util.concurrent.locks.*;
import java.util.*;
import java.lang.ref.*;
import com.runtimeverification.rvmonitor.java.rt.*;
import com.runtimeverification.rvmonitor.java.rt.ref.*;
import com.runtimeverification.rvmonitor.java.rt.table.*;
import com.runtimeverification.rvmonitor.java.rt.tablebase.AbstractIndexingTree;
import com.runtimeverification.rvmonitor.java.rt.tablebase.SetEventDelegator;
import com.runtimeverification.rvmonitor.java.rt.tablebase.TableAdopter.Tuple2;
import com.runtimeverification.rvmonitor.java.rt.tablebase.TableAdopter.Tuple3;
import com.runtimeverification.rvmonitor.java.rt.tablebase.IDisableHolder;
import com.runtimeverification.rvmonitor.java.rt.tablebase.IMonitor;
import com.runtimeverification.rvmonitor.java.rt.tablebase.DisableHolder;
import com.runtimeverification.rvmonitor.java.rt.tablebase.TerminatedMonitorCleaner;
import java.util.concurrent.atomic.AtomicInteger;

final class UAFMonitor_Set extends com.runtimeverification.rvmonitor.java.rt.tablebase.AbstractMonitorSet<UAFMonitor> {

UAFMonitor_Set(){
this.size = 0;
this.elements = new UAFMonitor[4];
}
final void event_create() {
int numAlive = 0 ;
for(int i = 0; i < this.size; i++){
UAFMonitor monitor = this.elements[i];
if(!monitor.isTerminated()){
elements[numAlive] = monitor;
numAlive++;

final UAFMonitor monitorfinalMonitor = monitor;
monitor.Prop_1_event_create();
if(monitorfinalMonitor.Prop_1_Category_fail) {
monitorfinalMonitor.Prop_1_handler_fail();
}
}
}
for(int i = numAlive; i < this.size; i++){
this.elements[i] = null;
}
size = numAlive;
}
final void event_use() {
int numAlive = 0 ;
for(int i = 0; i < this.size; i++){
UAFMonitor monitor = this.elements[i];
if(!monitor.isTerminated()){
elements[numAlive] = monitor;
numAlive++;

final UAFMonitor monitorfinalMonitor = monitor;
monitor.Prop_1_event_use();
if(monitorfinalMonitor.Prop_1_Category_fail) {
monitorfinalMonitor.Prop_1_handler_fail();
}
}
}
for(int i = numAlive; i < this.size; i++){
this.elements[i] = null;
}
size = numAlive;
}
final void event_delete1() {
int numAlive = 0 ;
for(int i = 0; i < this.size; i++){
UAFMonitor monitor = this.elements[i];
if(!monitor.isTerminated()){
elements[numAlive] = monitor;
numAlive++;

final UAFMonitor monitorfinalMonitor = monitor;
monitor.Prop_1_event_delete1();
if(monitorfinalMonitor.Prop_1_Category_fail) {
monitorfinalMonitor.Prop_1_handler_fail();
}
}
}
for(int i = numAlive; i < this.size; i++){
this.elements[i] = null;
}
size = numAlive;
}
}

class UAFMonitor extends com.runtimeverification.rvmonitor.java.rt.tablebase.AbstractAtomicMonitor implements Cloneable, com.runtimeverification.rvmonitor.java.rt.RVMObject {
protected Object clone() {
try {
UAFMonitor ret = (UAFMonitor) super.clone();
ret.pairValue = new AtomicInteger(pairValue.get());
return ret;
}
catch (CloneNotSupportedException e) {
throw new InternalError(e.toString());
}
}


int trans = 0;

static final int Prop_1_transition_create[] = {3, 1, 1, 3, 4};;
static final int Prop_1_transition_use[] = {4, 4, 2, 2, 4};;
static final int Prop_1_transition_delete1[] = {4, 0, 0, 0, 4};;
static final int distance[] = {1000000,1000000,1000000,1000000,0};

volatile boolean Prop_1_Category_fail = false;

private AtomicInteger pairValue;

UAFMonitor() {
this.pairValue = new AtomicInteger(this.calculatePairValue(-1, 0) ) ;


}

@Override public final int getState() {
	return this.getState(this.pairValue.get() ) ;
}
@Override public final int getLastEvent() {
	return this.getLastEvent(this.pairValue.get() ) ;
}
private final int getState(int pairValue) {
	return (pairValue & 7) ;
}
private final int getLastEvent(int pairValue) {
	return (pairValue >> 3) ;
}
private final int calculatePairValue(int lastEvent, int state) {
	return (((lastEvent + 1) << 3) | state) ;
}

private final int handleEvent(int eventId, int[] table) {
	int nextstate;
	while (true) {
		int oldpairvalue = this.pairValue.get() ;
		int oldstate = this.getState(oldpairvalue) ;
		nextstate = table [ oldstate ];
		int nextpairvalue = this.calculatePairValue(eventId, nextstate) ;
		if (this.pairValue.compareAndSet(oldpairvalue, nextpairvalue) ) {
			break;
		}
	}
	return nextstate;
}

final boolean Prop_1_event_create() {
{
	}

int nextstate = this.handleEvent(0, Prop_1_transition_create) ;
this.Prop_1_Category_fail = nextstate == 4;

return true;
}

final boolean Prop_1_event_use() {
{
	}

int nextstate = this.handleEvent(1, Prop_1_transition_use) ;
this.Prop_1_Category_fail = nextstate == 4;

return true;
}

final boolean Prop_1_event_delete1() {
{
	}

int nextstate = this.handleEvent(2, Prop_1_transition_delete1) ;
this.Prop_1_Category_fail = nextstate == 4;

return true;
}

final void Prop_1_handler_fail (){
{
		System.err.println("! hasNext() has not been called" + " before calling next() for an" + " iterator");
		this.reset();
	}

}

final void reset() {
this.pairValue.set(this.calculatePairValue(-1, 0) ) ;

Prop_1_Category_fail = false;
}



@Override
protected final void terminateInternal(int idnum) {
int lastEvent = this.getLastEvent();

switch(idnum){
}
switch(lastEvent) {
case -1:
return;
case 0:
//create
return;
case 1:
//use
return;
case 2:
//delete1
return;
}
return;
}

public static int getNumberOfEvents() {
return 3;
}

public static int getNumberOfStates() {
return 5;
}

}

public final class testRuntimeMonitor implements com.runtimeverification.rvmonitor.java.rt.RVMObject {
private static com.runtimeverification.rvmonitor.java.rt.map.RVMMapManager testMapManager;
static {
testMapManager = new com.runtimeverification.rvmonitor.java.rt.map.RVMMapManager();
testMapManager.start();
}

// Declarations for the Lock 
static final ReentrantLock test_RVMLock = new ReentrantLock();
static final Condition test_RVMLock_cond = test_RVMLock.newCondition();

private static boolean UAF_activated = false;

// Declarations for Indexing Trees 
private static final UAFMonitor UAF__Map = new UAFMonitor() ;


public static int cleanUp() {
int collected = 0;
// indexing trees
return collected;
}

// Removing terminated monitors from partitioned sets
static {
	TerminatedMonitorCleaner.start() ;
}
// Setting the behavior of the runtime library according to the compile-time option
static {
	RuntimeOption.enableFineGrainedLock(false) ;
}

public static final void createEvent() {
UAF_activated = true;
while (!test_RVMLock.tryLock()) {
Thread.yield();
}

UAFMonitor matchedEntry = null;
{
	// FindOrCreateEntry
	matchedEntry = UAF__Map;
}
// D(X) main:1
if ((matchedEntry == null) ) {
	// D(X) main:4
	UAFMonitor created = new UAFMonitor() ;
	matchedEntry = created;
}
// D(X) main:8--9
final UAFMonitor matchedEntryfinalMonitor = matchedEntry;
matchedEntry.Prop_1_event_create();
if(matchedEntryfinalMonitor.Prop_1_Category_fail) {
matchedEntryfinalMonitor.Prop_1_handler_fail();
}



test_RVMLock.unlock();
}

public static final void useEvent() {
UAF_activated = true;
while (!test_RVMLock.tryLock()) {
Thread.yield();
}

UAFMonitor matchedEntry = null;
{
	// FindOrCreateEntry
	matchedEntry = UAF__Map;
}
// D(X) main:1
if ((matchedEntry == null) ) {
	// D(X) main:4
	UAFMonitor created = new UAFMonitor() ;
	matchedEntry = created;
}
// D(X) main:8--9
final UAFMonitor matchedEntryfinalMonitor = matchedEntry;
matchedEntry.Prop_1_event_use();
if(matchedEntryfinalMonitor.Prop_1_Category_fail) {
matchedEntryfinalMonitor.Prop_1_handler_fail();
}



test_RVMLock.unlock();
}

public static final void delete1Event() {
UAF_activated = true;
while (!test_RVMLock.tryLock()) {
Thread.yield();
}

UAFMonitor matchedEntry = null;
{
	// FindOrCreateEntry
	matchedEntry = UAF__Map;
}
// D(X) main:1
if ((matchedEntry == null) ) {
	// D(X) main:4
	UAFMonitor created = new UAFMonitor() ;
	matchedEntry = created;
}
// D(X) main:8--9
final UAFMonitor matchedEntryfinalMonitor = matchedEntry;
matchedEntry.Prop_1_event_delete1();
if(matchedEntryfinalMonitor.Prop_1_Category_fail) {
matchedEntryfinalMonitor.Prop_1_handler_fail();
}



test_RVMLock.unlock();
}

}
