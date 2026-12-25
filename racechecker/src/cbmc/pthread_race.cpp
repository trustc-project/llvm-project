/*******************************************************************\

Module: Data-race analysis for ordinary pthread programs

\*******************************************************************/

#include "pthread_race.h"

#include <algorithm>
#include <cassert>
#include <set>
#include <stack>

#include <util/arith_tools.h>
#include <util/byte_operators.h>
#include <util/config.h>
#include <util/pointer_offset_size.h>
#include <util/prefix.h>
#include <util/simplify_expr.h>
#include <util/std_types.h>
#include <util/string2int.h>
#include <util/symbol.h>
#include <langapi/language_util.h>
#include <solvers/sat/satcheck_minisat2.h>

#include "bv_cbmc.h"

namespace
{

bool dynamic_access_offset(
  const exprt &raw_access,
  const namespacet &ns,
  irep_idt &root,
  exprt &offset)
{
  const exprt *access=&raw_access;
  while(access->id()==ID_typecast && access->operands().size()==1)
    access=&access->op0();

  const signedbv_typet offset_type(config.ansi_c.pointer_width);

  if(access->id()==ID_symbol)
  {
    root=to_symbol_expr(*access).get_identifier();
    offset=from_integer(0, offset_type);
    return true;
  }

  if(access->id()==ID_object_descriptor && access->operands().size()==2)
  {
    const object_descriptor_exprt &descriptor=
      to_object_descriptor_expr(*access);
    if(!dynamic_access_offset(descriptor.object(), ns, root, offset))
      return false;
    if(descriptor.offset().is_nil() || descriptor.offset().id()==ID_unknown)
      return false;
    offset=plus_exprt(
      offset, typecast_exprt(descriptor.offset(), offset_type));
    simplify(offset, ns);
    return true;
  }

  if(access->id()==ID_member && access->operands().size()==1)
  {
    const member_exprt &member=to_member_expr(*access);
    if(!dynamic_access_offset(member.struct_op(), ns, root, offset))
      return false;

    const typet &compound_type=ns.follow(member.struct_op().type());
    if(compound_type.id()==ID_union)
      return true;
    if(compound_type.id()!=ID_struct)
      return false;

    const mp_integer member_bytes=member_offset(
      ns, to_struct_type(compound_type), member.get_component_name());
    if(member_bytes<0)
      return false;
    offset=plus_exprt(offset, from_integer(member_bytes, offset_type));
    simplify(offset, ns);
    return true;
  }

  if(access->id()==ID_index && access->operands().size()==2)
  {
    const index_exprt &index=to_index_expr(*access);
    if(!dynamic_access_offset(index.array(), ns, root, offset))
      return false;

    const mp_integer element_bytes=pointer_offset_size(ns, access->type());
    if(element_bytes<0)
      return false;
    exprt scaled_index=mult_exprt(
      typecast_exprt(index.index(), offset_type),
      from_integer(element_bytes, offset_type));
    offset=plus_exprt(offset, scaled_index);
    simplify(offset, ns);
    return true;
  }

  if((access->id()==ID_byte_extract_little_endian ||
      access->id()==ID_byte_extract_big_endian) &&
     access->operands().size()==2)
  {
    const byte_extract_exprt &extract=to_byte_extract_expr(*access);
    if(!dynamic_access_offset(extract.op(), ns, root, offset))
      return false;
    offset=plus_exprt(
      offset, typecast_exprt(extract.offset(), offset_type));
    simplify(offset, ns);
    return true;
  }

  return false;
}

std::string observation_escape(const std::string &value)
{
  std::string result;
  result.reserve(value.size());
  for(std::string::const_iterator it=value.begin(); it!=value.end(); ++it)
  {
    switch(*it)
    {
    case '\\': result+="\\\\"; break;
    case '"': result+="\\\""; break;
    case '\n': result+="\\n"; break;
    case '\r': result+="\\r"; break;
    case '\t': result+="\\t"; break;
    default: result+=*it; break;
    }
  }
  return result;
}

std::string observation_expr(
  const exprt &expr,
  const namespacet &ns)
{
  if(expr.is_nil())
    return "<nil>";
  return observation_escape(from_expr(ns, "", expr));
}

struct dynamic_access_intervalt
{
  exprt byte_offset;
  exprt byte_width;
  mp_integer exact_offset;
  mp_integer exact_width;
  bool complete;
  bool exact;

  dynamic_access_intervalt():complete(false), exact(false)
  {
  }
};

bool is_dynamic_object_event(
  const symex_target_equationt::SSA_stept &event)
{
  return has_prefix(
    id2string(event.original_lhs_object.get_identifier()),
    "symex_dynamic::dynamic_object");
}

dynamic_access_intervalt describe_dynamic_access(
  const symex_target_equationt::SSA_stept &event,
  const namespacet &ns)
{
  dynamic_access_intervalt result;
  if(!is_dynamic_object_event(event))
    return result;

  const exprt &observed_access=
    event.original_access.is_nil() ?
      static_cast<const exprt &>(event.original_lhs_object) :
      event.original_access;

  irep_idt ignored_source_root;
  if(!dynamic_access_offset(
       observed_access, ns, ignored_source_root, result.byte_offset))
    return result;

  result.byte_width=size_of_expr(observed_access.type(), ns);
  if(result.byte_width.is_nil())
    return result;

  simplify(result.byte_offset, ns);
  simplify(result.byte_width, ns);
  result.complete=true;
  result.exact=
    !to_integer(result.byte_offset, result.exact_offset) &&
    !to_integer(result.byte_width, result.exact_width) &&
    result.exact_width>0;
  return result;
}

bool exact_dynamic_intervals_overlap(
  const dynamic_access_intervalt &first,
  const dynamic_access_intervalt &second)
{
  assert(first.exact);
  assert(second.exact);
  return first.exact_offset<second.exact_offset+second.exact_width &&
         second.exact_offset<first.exact_offset+first.exact_width;
}

exprt symbolic_dynamic_intervals_overlap_guard(
  const dynamic_access_intervalt &first,
  const dynamic_access_intervalt &second)
{
  assert(first.complete);
  assert(second.complete);

  // Promote by one bit before forming interval ends.  This prevents modular
  // overflow in offset+width from turning two overlapping byte intervals
  // into an apparently disjoint pair at the pointer-width boundary.
  const signedbv_typet comparison_type(config.ansi_c.pointer_width+1);
  const exprt first_offset=
    typecast_exprt(first.byte_offset, comparison_type);
  const exprt second_offset=
    typecast_exprt(second.byte_offset, comparison_type);
  const exprt first_width=
    typecast_exprt(first.byte_width, comparison_type);
  const exprt second_width=
    typecast_exprt(second.byte_width, comparison_type);
  const exprt zero=from_integer(0, comparison_type);

  // Half-open byte intervals overlap iff both widths are positive and each
  // start lies before the other interval's end:
  //   [o1,o1+w1) intersects [o2,o2+w2).
  return and_exprt(
    and_exprt(
      binary_relation_exprt(zero, ID_lt, first_width),
      binary_relation_exprt(zero, ID_lt, second_width)),
    and_exprt(
      binary_relation_exprt(
        first_offset, ID_lt, plus_exprt(second_offset, second_width)),
      binary_relation_exprt(
        second_offset, ID_lt, plus_exprt(first_offset, first_width))));
}

}

static bool is_lock_call(const symex_target_equationt::SSA_stept &event)
{
  if(!event.is_function_call())
    return false;

  return event.identifier=="c::pthread_mutex_lock" ||
         event.identifier=="c::pthread_rwlock_rdlock" ||
         event.identifier=="c::pthread_rwlock_wrlock";
}

static bool is_shared_lock_call(
  const symex_target_equationt::SSA_stept &event)
{
  return event.is_function_call() &&
         event.identifier=="c::pthread_rwlock_rdlock";
}

static bool is_unlock_call(const symex_target_equationt::SSA_stept &event)
{
  if(!event.is_function_call())
    return false;

  return event.identifier=="c::pthread_mutex_unlock" ||
         event.identifier=="c::pthread_rwlock_unlock";
}

static bool same_lock_address(
  const exprt &first,
  const exprt &second)
{
  return first==second;
}

static exprt lock_address_equal(
  const exprt &first,
  const exprt &second)
{
  if(same_lock_address(first, second))
    return true_exprt();
  return equal_exprt(first, second);
}

static void acquire_lock(
  race_eventt::guarded_lockst &held,
  const exprt &address,
  const exprt &guard)
{
  for(race_eventt::guarded_lockst::iterator it=held.begin();
      it!=held.end();
      ++it)
  {
    if(same_lock_address(it->address, address))
    {
      if(it->guard.is_true() || guard.is_true())
        it->guard=true_exprt();
      else
        it->guard=or_exprt(it->guard, guard);
      return;
    }
  }

  held.push_back(race_eventt::guarded_lockt(address, guard));
}

static void release_lock(
  race_eventt::guarded_lockst &held,
  const exprt &address,
  const exprt &unlock_guard,
  const namespacet &ns)
{
  for(race_eventt::guarded_lockst::iterator it=held.begin();
      it!=held.end();)
  {
    const exprt equal_address=
      lock_address_equal(it->address, address);

    // A lock remains held unless this unlock executes and denotes the same
    // lock address.  This handles conditional pointer aliases without either
    // retaining a definitely released lock or dropping an unrelated lock.
    it->guard=and_exprt(
      it->guard,
      not_exprt(and_exprt(unlock_guard, equal_address)));
    simplify(it->guard, ns);

    if(it->guard.is_false())
      it=held.erase(it);
    else
      ++it;
  }
}

pthread_concurrency_semanticst::pthread_concurrency_semanticst(
  const symex_target_equationt &equation,
  const namespacet &_ns):
  ns(_ns)
{
  std::map<unsigned, std::size_t> previous_by_thread;
  std::map<unsigned, std::size_t> first_by_thread;
  std::map<unsigned, std::size_t> last_by_thread;
  typedef race_eventt::guarded_lockst guarded_lockst;
  std::map<unsigned, guarded_lockst> held_exclusive_by_thread;
  std::map<unsigned, guarded_lockst> held_shared_by_thread;

  for(symex_target_equationt::SSA_stepst::const_iterator
      it=equation.SSA_steps.begin();
      it!=equation.SSA_steps.end();
      ++it)
  {
    const eventt *event=&(*it);
    const std::size_t id=nodes.size();
    const unsigned thread=event->source.thread_nr;

    nodes.push_back(event);
    node_ids[event]=id;
    hb_edges.push_back(std::vector<std::size_t>());

    if(first_by_thread.find(thread)==first_by_thread.end())
      first_by_thread[thread]=id;

    std::map<unsigned, std::size_t>::const_iterator previous=
      previous_by_thread.find(thread);
    if(previous!=previous_by_thread.end())
      add_hb_edge(previous->second, id);

    previous_by_thread[thread]=id;
    last_by_thread[thread]=id;

    const exprt &event_synchronization_address=event->synchronization_object;

    if(is_unlock_call(*event) && !event_synchronization_address.is_nil())
    {
      release_lock(
        held_exclusive_by_thread[thread],
        event_synchronization_address,
        event->guard,
        ns);
      release_lock(
        held_shared_by_thread[thread],
        event_synchronization_address,
        event->guard,
        ns);
    }

    if(event->is_shared_read() || event->is_shared_write())
    {
      event_exclusive_locks[event]=held_exclusive_by_thread[thread];
      event_shared_locks[event]=held_shared_by_thread[thread];
    }

    // Preserve the acquisition guard and combine it with both access guards
    // in the final SAT query.
    // A conditional unlock erases the lock conservatively because precise
    // path-sensitive lock-state merging is not represented here yet.
    if(is_lock_call(*event) &&
       !event_synchronization_address.is_nil())
    {
      guarded_lockst *held;
      if(is_shared_lock_call(*event))
        held=&held_shared_by_thread[thread];
      else
        held=&held_exclusive_by_thread[thread];

      acquire_lock(
        *held, event_synchronization_address, event->guard);
    }
  }

  // pthread_create is recorded with the pthread_t object used by the call.
  // symex_targett::thread_id_map maps that object to the spawned CBMC thread.
  for(std::size_t id=0; id<nodes.size(); ++id)
  {
    const eventt &event=*nodes[id];
    if(event.is_thread_create())
    {
      std::map<irep_idt, int>::const_iterator child=
        equation.thread_id_map.find(event.pthread_join_id);
      if(child!=equation.thread_id_map.end())
      {
        std::map<unsigned, std::size_t>::const_iterator first=
          first_by_thread.find(child->second);
        if(first!=first_by_thread.end())
          add_hb_edge(id, first->second);
      }
    }
    else if(event.is_thread_join())
    {
      std::map<irep_idt, int>::const_iterator child=
        equation.thread_id_map.find(event.pthread_join_id);
      if(child!=equation.thread_id_map.end())
      {
        std::map<unsigned, std::size_t>::const_iterator last=
          last_by_thread.find(child->second);
        if(last!=last_by_thread.end())
          add_hb_edge(last->second, id);
      }
    }
  }
}

void pthread_concurrency_semanticst::add_hb_edge(
  std::size_t source,
  std::size_t destination)
{
  if(source==destination)
    return;

  std::vector<std::size_t> &edges=hb_edges[source];
  if(std::find(edges.begin(), edges.end(), destination)==edges.end())
    edges.push_back(destination);
}

bool pthread_concurrency_semanticst::happens_before(
  std::size_t source,
  std::size_t destination) const
{
  const std::pair<std::size_t, std::size_t> key(source, destination);
  std::map<std::pair<std::size_t, std::size_t>, bool>::const_iterator cached=
    reachability_cache.find(key);
  if(cached!=reachability_cache.end())
    return cached->second;

  std::vector<bool> visited(nodes.size(), false);
  std::stack<std::size_t> work;
  work.push(source);

  bool reachable=false;
  while(!work.empty() && !reachable)
  {
    const std::size_t current=work.top();
    work.pop();

    if(visited[current])
      continue;
    visited[current]=true;

    const std::vector<std::size_t> &successors=hb_edges[current];
    for(std::vector<std::size_t>::const_iterator
        it=successors.begin();
        it!=successors.end();
        ++it)
    {
      if(*it==destination)
      {
        reachable=true;
        break;
      }

      if(!visited[*it])
        work.push(*it);
    }
  }

  reachability_cache[key]=reachable;
  return reachable;
}

bool pthread_concurrency_semanticst::may_happen_in_parallel(
  const race_eventt &first,
  const race_eventt &second) const
{
  if(first.thread_id()==second.thread_id())
    return false;

  return !happens_before(first.node_id, second.node_id) &&
         !happens_before(second.node_id, first.node_id);
}

exprt pthread_concurrency_semanticst::synchronization_guard(
  const race_eventt &first,
  const race_eventt &second) const
{
  if(first.event->atomic_section_id!=0 &&
     second.event->atomic_section_id!=0)
    return true_exprt();

  exprt result=false_exprt();
  for(race_eventt::guarded_lockst::const_iterator lock=
        first.exclusive_locks.begin();
      lock!=first.exclusive_locks.end();
      ++lock)
  {
    for(race_eventt::guarded_lockst::const_iterator other=
          second.exclusive_locks.begin();
        other!=second.exclusive_locks.end();
        ++other)
    {
      const exprt same_address=
        lock_address_equal(lock->address, other->address);
      result=or_exprt(
        result,
        and_exprt(
          and_exprt(lock->guard, other->guard), same_address));
    }

    for(race_eventt::guarded_lockst::const_iterator other=
          second.shared_locks.begin();
        other!=second.shared_locks.end();
        ++other)
    {
      const exprt same_address=
        lock_address_equal(lock->address, other->address);
      result=or_exprt(
        result,
        and_exprt(
          and_exprt(lock->guard, other->guard), same_address));
    }
  }

  for(race_eventt::guarded_lockst::const_iterator lock=
        first.shared_locks.begin();
      lock!=first.shared_locks.end();
      ++lock)
  {
    for(race_eventt::guarded_lockst::const_iterator other=
          second.exclusive_locks.begin();
        other!=second.exclusive_locks.end();
        ++other)
    {
      const exprt same_address=
        lock_address_equal(lock->address, other->address);
      result=or_exprt(
        result,
        and_exprt(
          and_exprt(lock->guard, other->guard), same_address));
    }
  }

  return result;
}

std::size_t pthread_concurrency_semanticst::node_id(
  const eventt *event) const
{
  std::map<const eventt *, std::size_t>::const_iterator found=
    node_ids.find(event);
  return found==node_ids.end() ? nodes.size() : found->second;
}

const race_eventt::guarded_lockst &
pthread_concurrency_semanticst::exclusive_locks(
  const eventt *event) const
{
  static const race_eventt::guarded_lockst empty;
  std::map<const eventt *, race_eventt::guarded_lockst>::const_iterator found=
    event_exclusive_locks.find(event);
  return found==event_exclusive_locks.end() ? empty : found->second;
}

const race_eventt::guarded_lockst &
pthread_concurrency_semanticst::shared_locks(
  const eventt *event) const
{
  static const race_eventt::guarded_lockst empty;
  std::map<const eventt *, race_eventt::guarded_lockst>::const_iterator found=
    event_shared_locks.find(event);
  return found==event_shared_locks.end() ? empty : found->second;
}

race_eventt pthread_concurrency_semanticst::make_event(
  const eventt *event) const
{
  return race_eventt(
    event,
    node_id(event),
    exclusive_locks(event),
    shared_locks(event));
}

static std::string source_key(
  const symex_target_equationt::SSA_stept &event)
{
  std::string result=id2string(event.original_lhs_object.get_identifier());
  result+="@"+i2string(event.source.thread_nr);
  result+="@"+id2string(event.source.pc->function);
  result+="@"+id2string(event.source.pc->source_location.get_file());
  result+="@"+id2string(event.source.pc->source_location.get_line());
  result+=event.is_shared_write() ? "@W" : "@R";
  return result;
}

static std::string dynamic_atomic_scope_key(
  const symex_target_equationt::SSA_stept &event)
{
  std::string result=id2string(event.original_lhs_object.get_identifier());
  result+="@"+i2string(event.source.thread_nr);
  result+="@"+id2string(event.source.pc->function);
  result+="@"+id2string(event.source.pc->source_location.get_file());
  result+=event.is_shared_write() ? "@W" : "@R";
  return result;
}

static bool is_c11_atomic_access(
  const symex_target_equationt::SSA_stept &event,
  const namespacet &ns)
{
  // Dynamic-object roots may lose the element qualifier.  The preserved
  // source-level subobject access still carries it, so consult both views.
  if(event.original_lhs_object.type().get_bool(ID_C_atomic) ||
     event.original_access.type().get_bool(ID_C_atomic))
    return true;

  const irep_idt identifier=
    event.original_lhs_object.get_identifier();
  const symbolt *symbol;
  return !identifier.empty() &&
         !ns.lookup(identifier, symbol) &&
         symbol->type.get_bool(ID_C_atomic);
}

static bool is_thread_safe_standard_stream(
  const symex_target_equationt::SSA_stept &event)
{
  const irep_idt &identifier=
    event.original_lhs_object.get_identifier();
  return identifier=="c::stdin" ||
         identifier=="c::stdout" ||
         identifier=="c::stderr";
}

static const exprt &skip_access_typecasts(const exprt &access)
{
  const exprt *current=&access;
  while(current->id()==ID_typecast && current->operands().size()==1)
    current=&current->op0();
  return *current;
}

// Return true only for pairs that are provably distinct subobjects.  Unknown
// and symbolic cases deliberately remain candidates, preserving the
// detector's conservative behaviour.
static bool definitely_disjoint_accesses(
  const exprt &first_access,
  const exprt &second_access,
  const namespacet &ns)
{
  if(first_access.is_nil() || second_access.is_nil())
    return false;

  const exprt &first=skip_access_typecasts(first_access);
  const exprt &second=skip_access_typecasts(second_access);
  if(first==second)
    return false;

  if(first.id()==ID_member && second.id()==ID_member)
  {
    const member_exprt &first_member=to_member_expr(first);
    const member_exprt &second_member=to_member_expr(second);
    if(first_member.struct_op()==second_member.struct_op() &&
       first_member.get_component_name()!=second_member.get_component_name())
      return true;

    return definitely_disjoint_accesses(
      first_member.struct_op(), second_member.struct_op(), ns);
  }

  if(first.id()==ID_index && second.id()==ID_index)
  {
    const index_exprt &first_index=to_index_expr(first);
    const index_exprt &second_index=to_index_expr(second);
    if(definitely_disjoint_accesses(
         first_index.array(), second_index.array(), ns))
      return true;

    if(first_index.array()==second_index.array())
    {
      exprt left=first_index.index();
      exprt right=second_index.index();
      simplify(left, ns);
      simplify(right, ns);
      if(left.is_constant() && right.is_constant() && left!=right)
        return true;
    }
  }

  return false;
}

void observe_dynamic_accesses(
  const symex_target_equationt &equation,
  const namespacet &ns,
  std::ostream &out)
{
  std::size_t total=0;
  std::size_t complete=0;
  std::size_t exact=0;
  std::size_t symbolic=0;
  std::size_t incomplete=0;
  std::size_t path_guarded=0;
  std::size_t root_rebound=0;

  out << "DYNAMIC_ACCESS_OBSERVATION mode=observe-only "
         "affects_race_detection=0\n";

  for(symex_target_equationt::SSA_stepst::const_iterator
      it=equation.SSA_steps.begin();
      it!=equation.SSA_steps.end();
      ++it)
  {
    if(!it->is_shared_read() && !it->is_shared_write())
      continue;

    const irep_idt event_root=
      it->original_lhs_object.get_identifier();
    if(!has_prefix(
         id2string(event_root), "symex_dynamic::dynamic_object"))
      continue;

    ++total;

    const exprt &observed_access=
      it->original_access.is_nil() ?
        static_cast<const exprt &>(it->original_lhs_object) :
        it->original_access;
    const bool used_root_fallback=it->original_access.is_nil();

    irep_idt described_root;
    exprt byte_offset;
    const bool has_offset=dynamic_access_offset(
      observed_access, ns, described_root, byte_offset);
    const bool root_matches=has_offset && described_root==event_root;
    exprt byte_width=size_of_expr(observed_access.type(), ns);
    if(!byte_width.is_nil())
      simplify(byte_width, ns);
    const bool has_width=!byte_width.is_nil();
    const bool has_guard=!it->guard.is_nil();
    // The SSA event's original_lhs_object is the authoritative allocation
    // candidate.  Some WITH-expression reads retain another conditional
    // branch in original_access; the byte offset and width are still valid,
    // so describe these as an explicit root rebound instead of discarding
    // the interval.  This normalization remains local to the observer.
    const bool uses_root_rebound=has_offset && !root_matches;
    if(uses_root_rebound)
      ++root_rebound;
    const bool is_complete=
      !event_root.empty() && has_offset && has_width && has_guard;
    const bool is_exact=
      is_complete && byte_offset.is_constant() && byte_width.is_constant();

    const char *precision;
    if(!is_complete)
    {
      precision="INCOMPLETE";
      ++incomplete;
    }
    else if(is_exact)
    {
      precision="EXACT";
      ++complete;
      ++exact;
    }
    else
    {
      precision="SYMBOLIC";
      ++complete;
      ++symbolic;
    }

    if(has_guard && !it->guard.is_true())
      ++path_guarded;

    out << "DYNAMIC_ACCESS_DESC"
        << " id=" << total
        << " thread=" << it->source.thread_nr
        << " kind=" << (it->is_shared_write() ? "W" : "R")
        << " root=\"" << observation_escape(id2string(event_root)) << "\""
        << " source_root=\""
        << observation_escape(id2string(described_root)) << "\""
        << " source_root_match=" << (root_matches ? 1 : 0)
        << " byte_offset=\""
        << (has_offset ? observation_expr(byte_offset, ns) : "<unknown>")
        << "\""
        << " byte_width="
        << (has_width ? observation_expr(byte_width, ns) : "unknown")
        << " path_guard=\"" << observation_expr(it->guard, ns) << "\""
        << " path_guarded="
        << (has_guard && !it->guard.is_true() ? 1 : 0)
        << " precision=" << precision
        << " access_origin="
        << (used_root_fallback ? "ROOT_FALLBACK" :
            uses_root_rebound ? "EVENT_ROOT_REBOUND" : "ORIGINAL_ACCESS")
        << " access=\"" << observation_expr(observed_access, ns) << "\""
        << " function=\""
        << observation_escape(id2string(it->source.pc->function)) << "\""
        << " file=\""
        << observation_escape(
             id2string(it->source.pc->source_location.get_file())) << "\""
        << " line=\""
        << observation_escape(
             id2string(it->source.pc->source_location.get_line())) << "\""
        << '\n';
  }

  out << "DYNAMIC_ACCESS_SUMMARY"
      << " total=" << total
      << " complete=" << complete
      << " exact=" << exact
      << " symbolic=" << symbolic
      << " incomplete=" << incomplete
      << " path_guarded=" << path_guarded
      << " root_rebound=" << root_rebound
      << " affects_race_detection=0\n";
}

void pthread_race_detectort::detect(
  std::vector<pthread_race_reportt> &reports)
{
  typedef symex_target_equationt::SSA_stept eventt;

  reports.clear();
  std::map<irep_idt, std::vector<race_eventt> > accesses_by_address;
  std::map<const eventt *, dynamic_access_intervalt> dynamic_intervals;
  typedef std::map<std::string, std::set<unsigned> > atomic_locationst;
  atomic_locationst precise_atomic_dynamic_events;

  // symex_atomic_end emits the guarded, atomic event for every dynamic
  // target.  Some dereference assignments also leave a guard-TRUE,
  // atomic-id-zero summary event for the same source instruction.  Retaining
  // both loses the atomic protection and creates a false race.  Record the
  // precise counterparts first so only that redundant summary is discarded.
  for(symex_target_equationt::SSA_stepst::const_iterator
      it=equation.SSA_steps.begin();
      it!=equation.SSA_steps.end();
      ++it)
  {
    if((it->is_shared_read() || it->is_shared_write()) &&
       is_dynamic_object_event(*it) && it->atomic_section_id!=0)
    {
      const unsigned line=unsafe_string2unsigned(
        id2string(it->source.pc->source_location.get_line()));
      if(line!=0)
        precise_atomic_dynamic_events[dynamic_atomic_scope_key(*it)]
          .insert(line);
    }
  }

  for(symex_target_equationt::SSA_stepst::const_iterator
      it=equation.SSA_steps.begin();
      it!=equation.SSA_steps.end();
      ++it)
  {
    // C11 atomic accesses synchronize through the language memory model and
    // do not constitute data races.  SSA expression types may have lost the
    // qualifier, so also consult the original symbol-table entry.
    if((!it->is_shared_read() && !it->is_shared_write()) ||
       is_c11_atomic_access(*it, ns) ||
       is_thread_safe_standard_stream(*it) ||
       id2string(it->source.pc->function)=="c::__CPROVER_initialize")
    {
      continue;
    }

    const eventt *event=&(*it);
    if(is_dynamic_object_event(*event))
    {
      if(dynamic_access_mode==DYNAMIC_ACCESS_OFF)
        continue;

      if(event->atomic_section_id==0 && event->guard.is_true())
      {
        const unsigned line=unsafe_string2unsigned(
          id2string(event->source.pc->source_location.get_line()));
        atomic_locationst::const_iterator precise=
          precise_atomic_dynamic_events.find(
            dynamic_atomic_scope_key(*event));
        // The summary source is recorded at atomic_end, one source line
        // after the precise write in the current symex encoding.
        if(line!=0 && precise!=precise_atomic_dynamic_events.end() &&
           (precise->second.find(line)!=precise->second.end() ||
            precise->second.find(line-1)!=precise->second.end()))
          continue;
      }

      const dynamic_access_intervalt interval=
        describe_dynamic_access(*event, ns);
      // Exact mode requires constant positive-width intervals.  Symbolic mode
      // also accepts complete symbolic intervals; their overlap is encoded
      // in the candidate guard below.
      if(!interval.complete ||
         (dynamic_access_mode==DYNAMIC_ACCESS_EXACT && !interval.exact))
        continue;
      dynamic_intervals[event]=interval;
    }
    else if(!it->is_program_var())
      continue;

    accesses_by_address[event->original_lhs_object.get_identifier()]
      .push_back(semantics.make_event(event));
  }

  satcheck_minisat_no_simplifiert prop_solver;
  prop_solver.set_message_handler(message_handler);
  bv_cbmct solver(ns, prop_solver);
  solver.set_message_handler(message_handler);

  // Encode data-flow once.  Guards already contain branch assumptions, so
  // setting every ASSUME event globally would incorrectly conjoin opposite
  // branches.  Global constraints and guarded SSA equalities are safe here.
  for(symex_target_equationt::SSA_stepst::const_iterator
      it=equation.SSA_steps.begin();
      it!=equation.SSA_steps.end();
      ++it)
  {
    if(it->is_assignment() && !it->ignore)
      solver.set_to_true(it->cond_expr);
    else if(it->is_constraint() && !it->ignore)
      solver.set_to_true(it->cond_expr);
  }

  std::set<std::string> reported_source_pairs;

  for(std::map<irep_idt, std::vector<race_eventt> >::const_iterator
      address=accesses_by_address.begin();
      address!=accesses_by_address.end();
      ++address)
  {
    const std::vector<race_eventt> &events=address->second;
    for(std::size_t first_index=0; first_index<events.size(); ++first_index)
    {
      for(std::size_t second_index=first_index+1;
          second_index<events.size();
          ++second_index)
      {
        const race_eventt &first=events[first_index];
        const race_eventt &second=events[second_index];

        if(first.thread_id()==second.thread_id())
          continue;
        if(first.is_read() && second.is_read())
          continue;
        std::map<const eventt *, dynamic_access_intervalt>::const_iterator
          first_dynamic=dynamic_intervals.find(first.event);
        std::map<const eventt *, dynamic_access_intervalt>::const_iterator
          second_dynamic=dynamic_intervals.find(second.event);
        if(first_dynamic!=dynamic_intervals.end() &&
           second_dynamic!=dynamic_intervals.end())
        {
          if(first_dynamic->second.exact && second_dynamic->second.exact &&
             !exact_dynamic_intervals_overlap(
               first_dynamic->second, second_dynamic->second))
            continue;
        }
        else if(definitely_disjoint_accesses(
                  first.event->original_access,
                  second.event->original_access,
                  ns))
          continue;
        if(!semantics.may_happen_in_parallel(first, second))
          continue;
        exprt guard=and_exprt(first.event->guard, second.event->guard);
        const bool dynamic_pair=
          first_dynamic!=dynamic_intervals.end() &&
          second_dynamic!=dynamic_intervals.end();
        if(dynamic_pair &&
           (!first_dynamic->second.exact || !second_dynamic->second.exact))
        {
          exprt symbolic_overlap=symbolic_dynamic_intervals_overlap_guard(
            first_dynamic->second, second_dynamic->second);
          simplify(symbolic_overlap, ns);

          // SAT of a symbolic overlap proves only that an overlap is possible.
          // Until pointer/thread provenance is complete, that is insufficient
          // for a definite race verdict (for example, per-thread indices and
          // complementary loop partitions).  Admit only overlap expressions
          // that are independently definite after simplification.
          if(!symbolic_overlap.is_true())
            continue;
        }
        exprt synchronization=
          semantics.synchronization_guard(first, second);
        if(synchronization.is_true())
          continue;
        // A symbolic lock-address equality still needs pointer-provenance
        // constraints.  Defer it in both dynamic modes instead of turning an
        // incomplete synchronization proof into a report.  Symbolic mode
        // expands byte intervals, not lock provenance.
        if(dynamic_pair && !synchronization.is_false())
          continue;
        if(!synchronization.is_false())
          guard=and_exprt(guard, not_exprt(synchronization));
        simplify(guard, ns);
        if(guard.is_false())
          continue;

        bvt assumptions;
        // Use the complete candidate condition, including the negated
        // synchronization guard.  Submitting only the two access guards here
        // would discard the lock condition computed above and report races
        // even when both accesses are protected on every feasible path.
        const literalt candidate_guard=solver.convert(guard);
        if(candidate_guard.is_false())
          continue;
        if(!candidate_guard.is_true())
          assumptions.push_back(candidate_guard);
        solver.set_assumptions(assumptions);
        const decision_proceduret::resultt result=solver.dec_solve();
        solver.set_assumptions(bvt());

        if(result!=decision_proceduret::D_SATISFIABLE)
          continue;

        std::string first_key=source_key(*first.event);
        std::string second_key=source_key(*second.event);
        if(second_key<first_key)
          std::swap(first_key, second_key);
        const std::string pair_key=first_key+"#"+second_key;
        if(!reported_source_pairs.insert(pair_key).second)
          continue;

        reports.push_back(pthread_race_reportt(first, second));
      }
    }
  }
}
