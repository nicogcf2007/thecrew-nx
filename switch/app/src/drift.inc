// Los Drift de Wild Run, dentro de manejo.cpp. Su fisica es la del juego con las fichas de PC; aqui esta lo que en PC hace el programa y la 360 no tiene.
// La ayuda que endereza el coche en los saltos (JumpHelp; en la 360, 8349C358: masa x (muelle x angulo - amortiguador x giro)) lleva en PC una parte mas, SlipAngle, y solo
// los Drift la usan con las ruedas en el suelo: GroundSpring 3 y GroundDamper 3 a partir de 10 grados de deriva (Min), o de 90 con el freno de mano (MinHandbrake).
// Sin ella el coche se cruzaba 40-50 grados al dar gas, y al corregir volvia de golpe a cero. Como el codigo de PC no se puede leer, que frena el amortiguador se ha elegido
// midiendo: lo que cambia la deriva (se queda quieta en unos 25 grados); si frena todo el giro, no pasa de 15 y no hay derrape.
// Prueba 21: «si se va hacia la derecha y giras a la izquierda, tarda demasiado en enderezarse». El amortiguador frenaba tambien la vuelta. Al girar hacia donde va el coche, el
// muelle tira mas y desde menos angulo, y lo que ya esta volviendo no se frena.
bool EsDrift(uint8_t* base, uint32_t ctl) {  // HelpRearDeccelForce y HelpRearDeccelEngineTorque: 10 y 50 en los 22 Drift y en nadie mas
  return Real(base, ctl + 1424) == 10.f && Real(base, ctl + 1428) == 50.f;
}
void Endereza(uint8_t* base, const Vehiculo& c, double dt) {
  if (const uint32_t embrague = REX_LOAD_U32(c.veh + 0x22C); embrague && Real(base, embrague + 0xB8) == .5f) Pon(base, embrague + 0xB8, REXCVAR_GET(thecrew_drift_embrague));
  const double k = REXCVAR_GET(thecrew_drift_ayuda);
  const uint32_t cuerpo = REX_LOAD_U32(c.ctl + 0x18);
  if (k <= 0 || !cuerpo || EnElSuelo(base, c.veh) < 2) return;
  const V3 lineal = Lee(base, c.ctl + 1952), angular = Lee(base, c.ctl + 1968), arriba = Lee(base, c.veh + 0x100);
  const double v = lineal.por(Lee(base, c.veh + 0xF0)), lado = lineal.por(Lee(base, c.veh + 0xE0)), deriva = std::atan2(lado, v);
  static struct { uint32_t ctl = 0; double deriva = 0; } antes[8];
  auto& a = antes[c.ctl >> 4 & 7];
  const double cambia = a.ctl == c.ctl ? (deriva - a.deriva) / dt : 0;
  a.ctl = c.ctl, a.deriva = deriva;
  const bool mano = Real(base, c.veh + 0xB0) > .1f;
  const double corrige = mano ? 0 : std::clamp(LeeMando().x * (deriva < 0 ? -1 : 1) * 1.3 - .15, 0., 1.);
  const double sobra = std::abs(deriva) - (mano ? 90 : 10 - 8 * corrige) / 57.2958, muelle = 3 + 6 * corrige, amortigua = 3 * (cambia * deriva < 0 ? 1 - .85 * corrige : 1);
  if (sobra <= 0 || v < 3 || arriba.z < .5) return;
  const double reparto = Real(base, cuerpo + 0x1A8) / Real(base, cuerpo + 0x1AC);  // la masa entre lo que cuesta girarlo
  Escribe(base, c.ctl + 1968, angular + arriba * ((std::copysign(muelle * sobra, -deriva) - amortigua * std::clamp(cambia, -4., 4.)) * reparto * k * dt));
}
