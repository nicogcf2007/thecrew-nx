// Comprobaciones de las pasadas de tras2.sh en el PC: cada constante metida en el codigo y cada modo de coma flotante dado
// por sabido se comparan con la realidad mientras se juega. En la consola no se compilan.
#include <atomic>

#include <rex/logging.h>

#if !defined(__SWITCH__)
extern "C" {
volatile unsigned long long g_rex_ro_checked = 0;
volatile unsigned long long g_rex_flush_flow_checked = 0;
void RexRoMismatch(unsigned address) noexcept {
  static std::atomic<int> n{0};
  if (n.fetch_add(1) < 50) REXLOG_ERROR("[pasadas] constante distinta en {:08X}", address);
}
void RexFlushFlowMismatch(int on) noexcept {
  static std::atomic<int> n{0};
  if (n.fetch_add(1) < 50) REXLOG_ERROR("[pasadas] modo de coma flotante distinto del previsto ({})", on);
}
}
#endif
