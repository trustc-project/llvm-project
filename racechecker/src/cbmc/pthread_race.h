/*******************************************************************\

Module: Data-race analysis for ordinary pthread programs

Purpose: Keep race-event extraction independent from the pthread MHP/HB
         semantics used to decide whether two accesses can run concurrently.

\*******************************************************************/

#ifndef CPROVER_CBMC_PTHREAD_RACE_H
#define CPROVER_CBMC_PTHREAD_RACE_H

#include <map>
#include <iosfwd>
#include <string>
#include <utility>
#include <vector>

#include <util/message.h>
#include <util/namespace.h>
#include <goto-symex/symex_target_equation.h>

struct race_eventt
{
  typedef symex_target_equationt::SSA_stept eventt;

  struct guarded_lockt
  {
    exprt address;
    exprt guard;

    guarded_lockt(const exprt &_address, const exprt &_guard):
      address(_address), guard(_guard)
    {
    }
  };

  typedef std::vector<guarded_lockt> guarded_lockst;

  const eventt *event;
  std::size_t node_id;
  guarded_lockst exclusive_locks;
  guarded_lockst shared_locks;

  race_eventt(
    const eventt *_event,
    std::size_t _node_id,
    const guarded_lockst &_exclusive_locks,
    const guarded_lockst &_shared_locks):
    event(_event),
    node_id(_node_id),
    exclusive_locks(_exclusive_locks),
    shared_locks(_shared_locks)
  {
  }

  bool is_write() const
  {
    return event->is_shared_write();
  }

  bool is_read() const
  {
    return event->is_shared_read();
  }

  unsigned thread_id() const
  {
    return event->source.thread_nr;
  }

  irep_idt address() const
  {
    return event->original_lhs_object.get_identifier();
  }
};

class concurrency_semanticst
{
public:
  virtual ~concurrency_semanticst()
  {
  }

  virtual bool may_happen_in_parallel(
    const race_eventt &first,
    const race_eventt &second) const=0;

  virtual exprt synchronization_guard(
    const race_eventt &first,
    const race_eventt &second) const=0;

  virtual race_eventt make_event(
    const symex_target_equationt::SSA_stept *event) const=0;

  virtual const char *name() const=0;
};

// Pthread semantics use a happens-before graph containing program-order,
// pthread_create and pthread_join edges.  Lock protection retains acquisition
// guards and is combined with access guards in the final SAT race query.
class pthread_concurrency_semanticst:public concurrency_semanticst
{
public:
  typedef symex_target_equationt::SSA_stept eventt;

  explicit pthread_concurrency_semanticst(
    const symex_target_equationt &equation,
    const namespacet &ns);

  virtual bool may_happen_in_parallel(
    const race_eventt &first,
    const race_eventt &second) const;

  virtual exprt synchronization_guard(
    const race_eventt &first,
    const race_eventt &second) const;

  virtual race_eventt make_event(const eventt *event) const;

  virtual const char *name() const
  {
    return "pthread-mhp-hb";
  }

  std::size_t node_id(const eventt *event) const;

  const race_eventt::guarded_lockst &exclusive_locks(
    const eventt *event) const;

  const race_eventt::guarded_lockst &shared_locks(
    const eventt *event) const;

private:
  std::vector<const eventt *> nodes;
  std::map<const eventt *, std::size_t> node_ids;
  std::vector<std::vector<std::size_t> > hb_edges;
  std::map<const eventt *, race_eventt::guarded_lockst>
    event_exclusive_locks;
  std::map<const eventt *, race_eventt::guarded_lockst>
    event_shared_locks;
  const namespacet &ns;
  mutable std::map<std::pair<std::size_t, std::size_t>, bool>
    reachability_cache;

  void add_hb_edge(std::size_t source, std::size_t destination);
  bool happens_before(std::size_t source, std::size_t destination) const;
};

struct pthread_race_reportt
{
  race_eventt first;
  race_eventt second;

  pthread_race_reportt(
    const race_eventt &_first,
    const race_eventt &_second):
    first(_first),
    second(_second)
  {
  }
};

enum dynamic_access_modet
{
  DYNAMIC_ACCESS_OFF,
  DYNAMIC_ACCESS_EXACT,
  DYNAMIC_ACCESS_SYMBOLIC
};

class pthread_race_detectort
{
public:
  pthread_race_detectort(
    symex_target_equationt &_equation,
    const namespacet &_ns,
    message_handlert &_message_handler,
    concurrency_semanticst &_semantics,
    dynamic_access_modet _dynamic_access_mode):
    equation(_equation),
    ns(_ns),
    message_handler(_message_handler),
    semantics(_semantics),
    dynamic_access_mode(_dynamic_access_mode)
  {
  }

  void detect(std::vector<pthread_race_reportt> &reports);

private:
  symex_target_equationt &equation;
  const namespacet &ns;
  message_handlert &message_handler;
  concurrency_semanticst &semantics;
  dynamic_access_modet dynamic_access_mode;
};

// Emit descriptions for dynamic-object accesses without adding them to the
// race candidate set.  This is intentionally an observation-only interface:
// it neither changes SSA events nor bypasses SSA_stept::is_program_var().
void observe_dynamic_accesses(
  const symex_target_equationt &equation,
  const namespacet &ns,
  std::ostream &out);

#endif
