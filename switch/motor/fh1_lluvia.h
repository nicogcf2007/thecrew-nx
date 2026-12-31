// the-crew-nx: when it rains, and how much of each thing there is meanwhile (fh1_dk_lluvia.cpp draws it).
//
// The times of the transitions are the PC version's (CITEntityWeatherSettings, BadWeatherTransition); how often it rains
// is not in its data, so it is a choice: every 8 to 16 minutes, for 7 to 12. The puddles take some two minutes to
// form and four to dry (test 21: the PC's times, 25 and 60 s, looked abrupt).
#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>

extern std::atomic<float> crew_lluvia_nube, crew_lluvia_gotas, crew_lluvia_mojado, crew_lluvia_charcos;  // 0 to 1

namespace crew {

class Lluvia {
 public:
  // `modo`: 0 never, 1 now and then, 2 always. `dentro`: a place with a roof (garage, dealer): it stops at once.
  // Returns how much of the bad weather there is (0 to 1).
  float Avanza(double ahora, int modo, bool dentro) {
    const float paso = float(std::clamp(ahora - antes_, 0.0, 0.25));
    antes_ = ahora;
    if (!cambia_) {
      cambia_ = ahora + Azar(300.0, 720.0);
    }
    if (ahora >= cambia_) {
      llueve_ = !llueve_;
      desde_ = ahora;
      cambia_ = ahora + (llueve_ ? Azar(420.0, 720.0) : Azar(480.0, 960.0));
    }
    const bool quiere = modo == 2 || (modo == 1 && llueve_);
    if (quiere != queria_) {
      queria_ = quiere;
      desde_ = ahora;
    }
    if (dentro || modo == 0) {
      nube_ = gotas_ = mojado_ = charcos_ = 0.0f;
    } else {
      const double va = ahora - desde_;
      // The PC's 8 s of clouds felt like a switch with the console's sky (it has no moving clouds): 20 s.
      Hacia(nube_, quiere ? 1.0f : 0.0f, paso / 20.0f);
      Hacia(gotas_, quiere && nube_ > 0.6f ? 1.0f : 0.0f, paso / (quiere ? 6.0f : 3.0f));
      if (!quiere || gotas_ > 0.2f) {
        Hacia(mojado_, quiere ? 1.0f : 0.0f, quiere ? paso / 35.0f : va > 20.0 ? paso / 240.0f : 0.0f);
      }
      if (!quiere || mojado_ > 0.6f) {
        Hacia(charcos_, quiere ? 1.0f : 0.0f, quiere ? paso / 120.0f : va > 30.0 ? paso / 200.0f : 0.0f);
      }
    }
    crew_lluvia_nube.store(nube_, std::memory_order_relaxed);
    crew_lluvia_gotas.store(gotas_, std::memory_order_relaxed);
    crew_lluvia_mojado.store(mojado_, std::memory_order_relaxed);
    crew_lluvia_charcos.store(charcos_, std::memory_order_relaxed);
    return nube_;
  }

 private:
  static void Hacia(float& v, float meta, float paso) { v = v < meta ? std::min(v + paso, meta) : std::max(v - paso, meta); }
  double Azar(double a, double b) {
    semilla_ ^= semilla_ << 13, semilla_ ^= semilla_ >> 17, semilla_ ^= semilla_ << 5;
    return a + (b - a) * double(semilla_ % 10007u) / 10007.0;
  }

  double antes_ = 0, cambia_ = 0, desde_ = 0;
  float nube_ = 0, gotas_ = 0, mojado_ = 0, charcos_ = 0;
  bool llueve_ = false, queria_ = false;

 public:
  uint32_t semilla_ = 2463534242u;
  bool empezo_ = false;
};

}  // namespace crew
