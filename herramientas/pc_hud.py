"""Pasa el HUD y los menus de The Crew de PC (los de Wild Run) a la version de 360: las peliculas .bwf son iguales por fuera (GFX 8), solo hay que llevar las imagenes que usan.
  python -X utf8 herramientas/pc_hud.py CARPETA_PC ORIGEN/gui.fat DESTINO/gui.fat [pelicula...]     (peliculas por su nombre: widgets\\unittachymeter; sin ninguna, todas las de PELIS y los tableros de las motos)"""
import sys,os,struct,re
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from fat_cambia import cambia,indice; import nombres as N, pc_texturas as T; from lzo1x import comprime; from as2 import Pelicula
# Las que se pasan si no se dice otra cosa. Las imagenes, a 2/3: son para 1080p y el HUD va a 720p
PELIS=r'''widgets\unittachymeter widgets\unitminimap widgets\unitbackontrack widgets\unitkudos widgets\unitmissionsendwait widgets\unitmultiplier
widgets\unitskilldescription widgets\unitskipcinematic widgets\unitwrongway widgets\unitskillbar widgets\unitmissionsinformations
widgets\unitobjectivebar tags\offscreenarrows tags\playerminimized3dlight tags\aiminimized3dlight tags\tagspot tags\tagwaypoint widgets\unitlandmark
widgets\unitgroup widgets\unitnotif widgets\unitpolice widgets\unitspectatemode menus\hudcommmsg _2d\loadingscreen _3d\mission\missiontargetfloorarea
_3d\roadsigns\city1lane _3d\roadsigns\city2lane _3d\roadsigns\city3lane widgets\unitrewardfinal'''.split()
# Los menus. De 360 se quedan common\lib_bis (con la de PC el juego muere al cargar), hudbootsequence, hudlobby, hudfriendlist y las pestanas en linea del panel del jugador
# (pm_community, pm_wall, pm_challenges, pm_leaderboards, pm_faction). Y hudwikicontent (las paginas de la wiki): son las mismas, y la de los mandos en PC pide textos que 360 no tiene
PELIS+=r'''_3d\roadsigns\allmiles common\lib common\libhighres menus\hudcarconfigurator menus\hudcardealer menus\hudchoosefaction menus\hudcinematic
menus\hudcollection menus\hudggmap menus\hudheadquarter menus\hudlogin menus\hudmetagame menus\hudprofilemenu menus\hudsmartphone
menus\hudsmartphonewiki menus\modalbox menus\pm_achievements menus\pm_replays menus\pm_stats menus\sp_autoequip menus\sp_carorder
menus\sp_missiondiary menus\sp_options menus\sp_radio menus\sp_radioplaylist menus\sp_repair menus\sp_tutorial tags\ghost3d tags\playerminimized3d
tags\tagstickfinishgate widgets\unitgeoname widgets\unitvisiophone'''.split()
ESCALA=2/3
def descomprime():
    """la funcion lzo de pc_coches.py, sin cargar lo demas"""
    H=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'pc_coches.py'),encoding='utf-8').read().split('\n'); a=next(k for k,l in enumerate(H) if l.startswith('def lzo(')); b=next(k for k in range(a+1,len(H)) if H[k][:1] not in(' ','')); d={}; exec('\n'.join(H[a:b]),d); return d['lzo']
class Pc:
    """lo que hay en los gui*.fat de PC, con los parches por delante"""
    def __init__(s,d,fats=('gui_patch_1','gui_patch','gui')):
        s.d=d; s.i={}; s.lzo=descomprime()
        for n in fats:
            for h,e in indice(f'{d}/{n}.fat')[1].items(): s.i.setdefault(h,(n,e))
    def lee(s,h):
        if h not in s.i: return None
        n,(_,esq,tam,com,pos)=s.i[h]
        with open(f'{s.d}/{n}.dat','rb') as f: f.seek(pos); a=f.read(com)
        return s.lzo(a,tam) if esq else a
clave=lambda n:'%016X'%N.clave(n)
def etiquetas(d,p,z):
    while p<z:
        h,=struct.unpack_from('<H',d,p); q=p+2; t=h>>6; l=h&63
        if l==63: l,=struct.unpack_from('<I',d,q); q+=4
        yield t,q,l
        if t==0: return
        p=q+l
def imagenes(b):
    """[(archivo.dds, ancho, alto)] de las imagenes de fuera que usa una pelicula"""
    d=b[b.index(b'GFX'):]; p=8+(5+4*(d[8]>>3)+7)//8+4; r=[]
    for t,q,l in etiquetas(d,p,len(d)):
        if t==1009: x=d[q:q+l]; n=x[10]; m=x[11+n]; r.append((x[12+n:12+n+m].decode('latin1'),*struct.unpack_from('<2H',x,6)))
    return r
def pasa(b,escala=1.):
    """una imagen de PC (DXT5 sin niveles) al formato de 360, mas pequena si escala<1"""
    if escala>=1: return T.xbt(b,0)
    from PIL import Image
    w,h,cc,s=T.leepc(b); assert cc=='DXT5'; q=s[0]; bh,bw=q.shape[:2]
    v=np.concatenate([T.color(q[...,8:],False),T.bc4(q[...,:8])[...,None]],-1).reshape(bh,bw,4,4,4).transpose(0,2,1,3,4).reshape(bh*4,bw*4,4)[:h,:w]
    W,H=[max(4,int(round(x*escala/4))*4) for x in(w,h)]; W,H=[x//128*128 if x>128 and x//128*128>=.74*x else x for x in(W,H)]     # la memoria va en cuadros de 128x128: si por poco se pasa a otro cuadro, se encoge
    if (W,H)==(w,h): return T.xbt(b,0)
    a=v[...,3:]/255; v=np.concatenate([v[...,:3]*a,v[...,3:]],-1); f=lambda c:np.asarray(Image.fromarray(v[...,c].astype(np.float32),'F').resize((W,H),Image.BOX if W<w/1.9 else Image.LANCZOS)); v=np.stack([f(c) for c in range(4)],-1).clip(0,255)
    v[...,:3]=np.where(v[...,3:]>1,v[...,:3]*255/np.maximum(v[...,3:],1),0).clip(0,255); m=v.reshape(H//4,4,W//4,4,4).transpose(0,2,1,3,4).reshape(H//4,W//4,16,4); m=np.concatenate([T.alfa(m[...,3]),T.tinta(m[...,:3])],-1)
    n,=struct.unpack_from('<I',b,8); c=b[:4][::-1] if b[:4]==b'TBX\0' else b[:4]
    return b'\0XBT'+struct.pack('>3I',0x0f,0x28,4)+b''.join(b[i:i+4][::-1] for i in range(16,32,4))+b[32:n]+T.cabecera(W,H,1,20,16)+T.mosaico([m],W,H,16)
# Los modos de mision que conoce el motor de 360 y que la pelicula de PC ya no tiene, por el que mas se les parece
MODOS="""var _modos = {OrientationRace: 'AtoBRace', GrandPrix: 'AtoBRace', Rally: 'AtoBRace', Chase: 'Drive', BountyHunter: 'Takedown', Escort: 'Drive', Formation: 'Drive', Getaway: 'Drive',
 HighwayBattle: 'Drive', Interaction: 'Drive', Tether: 'Drive', Taxi: 'Drive', PopCorn: 'Drive', FollowTheLeader: 'Tail', ScoreAttack: 'Climb', Smash: 'Collect'};
function _modo() { if (_modos[_root.GameMode] != undefined) _root.GameMode = _modos[_root.GameMode]; }
"""
# El recuadro del grupo y de la clasificacion: el motor de 360 habla con cada hueco (groupItemN) por otras funciones; en la de PC el hueco es N.item.
# mode: 0 ninguno, 1 grupo, 2 mision, 3 cooperativa, 4 carrera, 5 solo. tipo de jugador: 1 local, 2 otro, 3 maquina, 5-8 equipos azul y rojo (7 y 8 el propio)
GRUPO="""var _pg = IT.Widgets.AS.HUDGroup.prototype;
_pg._crea = _pg.createGroupItem;
_pg.createGroupItem = function() { this._crea(); this._stunt._visible = false; this._lfc._visible = false; this._currentMode = 0; for (var i = 0; i < this._aList.length; i++) this._hueco(this._aList[i]); };
_pg.UpdateWidgetPosition = function(n) {};
_pg.getSlotItem = function(i) { return this._aList[i]._parent; };
_pg.setMode = function(m, f) { if (m != 0) for (var i = 0; i < this._aList.length; i++) this._aList[i]._parent.setMode(m, f); };
_pg._hueco = function(it) {
 var h = it._parent; h._tipo = 0; h._yb = 0; h.groupItem = it.groupItem; h._m = -1; it._y = 0; it.owner = {MODE: 4, updatePosition: function() {}, clearMaster: function() {}, getLabel: function(v) { return v == 4 ? 'RaceVisible' : v == 5 ? 'WaitingCrew' : v == 1 || v == 0 ? 'Group' : 'Mission'; }};
 h._pon = function(m) { if (this._m != m) { this._m = m; this.item.owner.MODE = m; this.item.MODE = m; } };
 h.setMode = function(m, f) { if (f || this._mm != m) { this._mm = m; this._m = -1; this._pon(m == 4 ? 4 : m == 5 ? 1 : m); } };
 h.displaySpecInfo = function(si, id) { var g = this.item.groupItem; if (si) { this._pon(id == 'Race' || id == 'Score' ? 4 : id == 'CoopScore' ? 3 : 2); g.rank._visible = id == 'Race' || id == 'Score' || id == 'CoopScore'; g.score._visible = id == 'CoopScore'; } else g.rank._visible = false; };
 h.displayPlayerInfo = function(si, nv, ca, traje, vida, conduce) { var g = this.item.groupItem; if (si) { this.updatePlayerInfo(nv, ca, traje); if (conduce != undefined) this.item.updateDrivingMod(conduce); }
  g.car_info._visible = si; g.XpPlayer._visible = si; };
 h.updatePlayerInfo = function(nv, ca, traje) { this.item.updatePlayerInfo(this._tipo != 3, nv, ca, traje); };
 h.updateDrivingMod = function(c) { this.item.updateDrivingMod(c); };
 h.UpdateRank = function(n, letras) { this.item.updateRank(n, letras); };
 h.setPlayerSpeakerChange = function(e) { this.item.isSpeaking = e == 'on'; };
 h.updateGroupLeader = function(si) { this.item.isMaster = si; };
 h.updatePlayerTeam = function(e) { this.item.groupItem.Bg.gotoAndPlay(e); };
 h.updateDeadplayer = function(si) { this.item.isDead = si; };
 h.updateSkillScore = function(n) { this.item.SCORE = n; };
 h.updateCheckpoint = function(n, t) {};
 h.updateLap = function(n, t) {};
 h.updateCoopScore = function(n, t, si) { this.item.groupItem.score._visible = true; this.item.SCORE = n; };
 h.displayRichPresence = function(si, id, p) { this.item.displayRichPresence(si, id, p); };
 h.playerLeaved = function(e) { this.item.isLeaved = e == 'on'; };
 h.getPlayerImageLoader = function() { return this.item.uiLoader; };
 h.getPlayerImageStroke = function() { return this.item.stroke; };
 h.getCarShapeImageLoader = function() { return this.item.uiLoader; };
 h.SetPlayerType = function(t) { this._tipo = t; var i = this.item; if (t == 4) { i.OnAppearWaitingCrew(); return; } if (t == 0) return;
  var e = t == 1 ? 1 : t == 5 ? 2 : t == 6 ? 4 : t == 7 ? 3 : t == 8 ? 5 : 0; i.team = e; i.onHandle_updateLocalPlayer(t == 1 || t > 6); i.isPlayer = t != 3; i.groupItem.XpPlayer.gotoAndStop(t == 3 ? 'bot' : 'player'); };
 h.SetPlayerID = function(id, si) { this._id = id; if (si) this.item.groupItem.refresh(id); };
 h.SetPlayerName = function(t) { this.item.setPlayerName(t); };
 h.SetWaitingSentence = function(t) { this.item.SetWaitingSentence(t); };
 h.SetGroupStatus = function(e) { this.item.groupItem.waitingGroupMC._visible = e == 'inviting'; };
 h.updatePosition = function(n) { this._yb = n * 40; if (this._i == undefined || !this._si) this._y = this._yb; this._i = n; };
 h.setIndex = h.updatePosition;
 h.onEnterFrame = function() { var d = this._yb - this._y; if (d > 1 || d < -1) this._y += d * 0.3; else if (d != 0) this._y = this._yb; };
 h.getCurrentIndex = function() { return this._i; };
 h.Clear = function() {};
 h._ve = function(q, si) { var i = this.item; i._visible = si; i.m_visible = si; i._isVisible = si; i.gotoAndPlay(q); };
 h.OnPlayerEnter = function() { if (!this._si) this._ve('appearNew', true); this._si = true; this.item.groupItem.gotoAndPlay('AppearNew'); this._m = -1; };
 h.OnPlayerQuit = function() { if (this._si) this._ve('leaveGroup', true); this._si = false; };
 h.OnAppearWaitingCrew = function() { if (!this._si) this._ve('appear', true); this._si = true; this.item.groupItem.gotoAndPlay('WaitingCrew'); };
 h.OnAppear = function() { if (!this._si) this._ve('appear', true); this._si = true; };
 h.OnInvisible = function() { if (this._si) this._ve('invisible', false); this._si = false; };
 h.OnDisappear = function() { if (this._si) this._ve('disappear', true); this._si = false; };
};"""
# La pantalla final (mision, habilidad, subida de nivel, pieza ganada): el motor de 360 no dice de que se trata (CurRewardMode) mas que con el icono, no da los marcadores
# en linea (se quitan, como en menus_sin_red.py) y rellena la experiencia por la barra vieja (end_screen.xp...progressBar): aqui sus llamadas pasan a la fila de PC.
FINAL="""var _pasos = setRewardStep;
setRewardStep = function() {
 var i = _root.CurIcon; var s = i == 'skill'; var m = _root.CurrentMedalRarity;
 _root.CurRewardMode = s ? 'skill' : 'mission'; _root.freerideReward = s; _root.isInChallenge = false; _root.OnlyLevelUp = false; _root.MissionHasDetails = false; _root.BestRace = true;
 if (_root.CurDifficulty == 'red') _root.CurDifficulty = 'red_2';
 _root.RS_Medal = m != undefined && m != 'none' && m != '' && !(s && !_root.MissionSuccess);
 _root.RS_WinPart = _root.EnableWinPart ? (_root.RS_WinPart ? 1 : _root.dress == 'fullstock' ? 5 : 4) : 0; _root.IsPhysicalPart = true; _root.RS_SmartLoot = false;
 _pasos(); if (i == 'event') _root.StartScreenMsg = '$EventFinished'; _root.DisplayLeaderboards = false;
};
var _tarjetas = defineRewardCartArray;
defineRewardCartArray = function(anim) {
 _tarjetas(anim); var a = []; var t = _root.RewardCartArray;
 for (var i = 0; i < t.length; i++) {
  var c = t[i];
  if (c.p_id == 'score') { c.p_title = '$Score'; c.p_unit = '$PTS'; }
  if (c.p_id == 'progressionMc') {
   var d = [{p_full: true, p_title: '$Experience', p_maxScore: 1, p_prevScore: 0, p_finalScore: 0, p_score: _root.XPValue, p_unit: '$XP', p_current: '', p_currentValue: '', p_target: '', p_targetValue: undefined}];
   if (_root.CurIcon == 'metagame' && _root.ReputationValue > 0) d.push({p_full: false, p_title: '$Reputation', p_score: _root.ReputationValue, p_unit: '$RP'});
   d.push(c.p_data[c.p_data.length - 1]); c.p_data = d; c.p_height = 90 + 40 * d.length;
  }
  if (c.p_id != 'leader' && c.p_id != 'record') a.push(c);
 }
 _root.RewardCartArray = a; defineEndScreenHeight(); return true;
};
function initLevelUp() { _root.CurRewardMode = 'external'; _root.OnlyLevelUp = true; _root.freerideReward = false; _root.CurrentStep = 'level_up'; MyClip.gotoAndPlay('nextStep'); MyClip.openLevelUp(); }
function updateLinePlayerName(n, t) {}
function _muestra(c) { var l = c.PartLvlLocked == true ? 'lock' : 'default'; c.gotoAndPlay(_root.CurrentPartRarity); c.stroke.gotoAndStop(l); c.levelTextClip.gotoAndStop(l); c.ic.gotoAndStop(l); }"""
FINAL_FIN="""updateFilter = function(id) {}; toggleDetails = function() {};
var _salta = skipEndScreen; skipEndScreen = function() { _salta(); leader.gotoAndStop('default'); };
var _botones = setButtonBar; setButtonBar = function() { if (_root.MissionSuccess || _root.freerideReward) _root.openButtonBar('rs_mission_score'); else _botones(); };
function _xp() {
 var b = xp.xpBar_master.XPBar.progressBar; _root._fila = progressionMc.stat0; _root._barra = b;
 if (!b._pc) {
  b._pc = true; b._sb = b.SetBounds; b._si = b.SetProgressBarXpStartValue; b._sf = b.SetProgressBarXpFinalValue; b._sp = b.SetProgressBar; b._sn = b.IncProgressBar; b._sm = b.SetToMaxLevel;
  b.SetBounds = function(n, s) { _root._barra._sb(n, s); _root._fila.setCurrentValue('$LVL', n); _root._fila.setTargetValue('$LVL', s); };
  b.SetProgressBarXpStartValue = function(v) { _root._barra._si(v); _root._x0 = v; };
  b.SetProgressBarXpFinalValue = function(v) { _root._barra._sf(v); _root._fila.xp.MAX_VALUE = v - _root._x0; };
  b.SetProgressBar = function(r, v) { _root._barra._sp(r, v); _root._fila.xp.setValue(v - _root._x0, true); };
  b.IncProgressBar = function(r, v) { _root._barra._sn(r, v); _root._fila.xp.VALUE = v - _root._x0; };
  b.SetToMaxLevel = function() { _root._barra._sm(); _root._fila.xp.MAX_VALUE = 1; _root._fila.xp.setValue(1, true); };
 }
 if (_root.RS_LevelUp) fscommand('rs_display_xp'); else fscommand('rs_start_xp_end_screen');
}"""
# Un <img> dentro de un texto (los botones que nombra la wiki) solo se pinta si su imagen ya esta cargada: la pelicula de inicio de 360 los pone todos fuera de la pantalla; la de PC, no
PRECARGA="var _b = ['B', 'Y', 'X', 'Start', 'RT', 'RS', 'RB', 'LT', 'LS', 'LB', 'Back', 'RS_Clic', 'LS_Clic'], _n = 0; for (_n = 0; _n < _b.length; _n++) _root.attachMovie(_b[_n] + '_Multi', '_pre' + _n, 9000 + _n, {_x: 400 + 90 * _n, _y: 1200});"
# Trozos del codigo de una pelicula de PC que se saltan: (principio, fin), contados desde GFX. En el panel de las misiones, jugar con otros (sin conexion no se puede)
SALTOS={'widgets\\unitnotif':[(0x11A80,0x11B3D),(0x11D4F,0x11E0C)]}
def salta(b,trozos):
    d=bytearray(b); g=d.index(b'GFX')
    for a,z in trozos: a+=g; z+=g; assert d[a]==0x96 and d[z-2:z]==b'\x52\x17',('otra version de la pelicula',hex(a-g)); d[a:a+5]=b'\x99'+struct.pack('<Hh',2,z-a-5)
    return bytes(d)
# La carta de una pieza (tuneador movil, diario de misiones, pantalla final): el motor de 360 la rellena por estas funciones, que la de PC cambio por updatePartInfo; sin ellas sale
# la de fabrica (SmartLoot, nivel 99)
CARTA="""var _ca = IT.Common.AS.ITCarItem.prototype;
_ca.updatePartsData = function(nombre, nivel) { this.txt_partname.text = nombre; this.levelTextClip.Nb.levelText.text = nivel == 0 ? '?' : String(nivel); };
_ca.updatePictoKeyFrame = function(q) { this.ic.stts.gotoAndStop(q); };
_ca.updateBonusKeyFrame = function(q) { this.bonus.gotoAndStop(this.val_rarity == undefined || this.val_rarity == 'normal' ? 'default' : q); };
_ca.updateQualityKeyFrame = function(q) { this.rarity.gotoAndStop(q); };
_ca.updateQualityColor = function(r, g, b) {};
_ca.updateMaybeClip = function(si) {};
_ca.getIconLoaderClip = function() { return undefined; };
_ca.getBrandLoaderClip = _ca.getIconLoaderClip;
_ca.addProperty('TYPE', function() { return 1; }, function() {});"""
# Los menus, como los deja el port en 360 (menus_nintendo.py y menus_sin_red.py): sin tienda, codigos ni Uplay en el principal, sin jugar con otros en los de una mision (los que se
# quedarian vacios no se tocan) y sin las pestanas en linea del panel del jugador
def quita(lista,campo,*ids): return "var _l = %s, _q = [], _i = 0; for (_i = 0; _i < _l.length; _i++) if ('|%s|'.indexOf('|' + _l[_i].%s + '|') < 0) _q.push(_l[_i]); if (_q.length > 0) %s = _q;"%(lista,'|'.join(ids),campo,lista)
ARBOL="""var _te = IT.Common.AS.Lists.%s.prototype;
if (_te._fuenteArbol == undefined) { _te._fuenteArbol = _te._updateDataSource; _te._updateDataSource = function() { var t = _root.%s, m = {}, j = 0, q = '';
 for (j = 0; j < t.length; j++) if (t[j].s_type != undefined) { q = t[j].s_parent_3; if (q == undefined || q == 'none') q = t[j].s_parent_2; if (q == undefined || q == 'none') q = t[j].s_parent_1;
  t[j].parent = m[q] == undefined ? null : m[q]; if (t[j].s_id != 'none') m[t[j].s_id] = j; if (t[j].s_id == 'general') t[j].expanded = true; }
 this._fuenteArbol(); }; }"""
EXOTICO="function _exotico(d) { return d == 'monster' || d == 'drift' || d == 'dragster'; } "
ARREGLOS={
 'widgets\\unitpolice':lambda p:p.cuadro('raiz',1,'function openMostWantedBlink() {} function closeMostWantedBlink() {}'),
 'widgets\\unitobjectivebar':lambda p:p.cuadro('sprite684',1,MODOS+"""var _objetivo = setObjectif; setObjectif = function() { _modo(); _objetivo(); };
 var _actualiza = Update; Update = function() { _modo(); _actualiza(); };"""),
 'widgets\\unitgroup':lambda p:p.init('IT.Widgets.AS.HUDGroup',GRUPO),
 # 'red' (Imposible en 360) es Muy dificil en PC, que ademas no esta en los textos de 360
 'widgets\\unitmissionsinformations':lambda p:p.cuadro('sprite152',1,"var _centro = EnterCenter; EnterCenter = function() { if (_root.CurDifficulty == 'red') _root.CurDifficulty = 'red_2'; _centro(); };"),
 'menus\\hudlogin':lambda p:p.cuadro('sprite293',1,"var _menu = setBootChoiceMenu; setBootChoiceMenu = function() { "+quita('setMenu','c_id','shop','redeem','uplay','xbox_help','select_profile')+" _menu(); };")
  # un rotulo de desarrollo, «Press to play Online / Offline», que ensena pressStart mientras carga el menu
  .cuadro('raiz',1,PRECARGA+" play_offline._y = 3000;"),
 'common\\lib':lambda p:(p.init('IT.Common.AS.ITCarItem',CARTA),p.cuadro('sprite3530',1,"var _menu = setChoiceMenu; setChoiceMenu = function() { "+quita('setMenu','c_id','coop','multi','coop_stunts','frc_play_coop','play_coop','send_friends','gamertag')+" if (num_menu >= setMenu.length) num_menu = 0; _menu(); };"),
  p.cuadro('sprite2969',1,"var _abre = Open; Open = function(a, b, c) { _abre(a, b, c); if (carPartClip.val_rarity != undefined) carPartClip.rarity.gotoAndStop(carPartClip.val_rarity); };"),
  # 'red' (Imposible en 360) es Muy dificil en PC, que ademas no esta en los textos de 360
  p.cuadro('Difficulty_Choice_TEXT',41,"txt2.gotoAndStop('red_2'); MyString = '$Impossible'; setDifficultyText();"),
  # comprar puntos de equipo es de la tienda
  p.cuadro('buy_popup',1,"var _barra = openButtonBar_Buy; openButtonBar_Buy = function(id) { _barra(id == 'buy_popup_default' ? 'only_B' : id); }; onPressedX = function() {}; openBuyCC = function() { rootClipCC._visible = false; cancelBuyCC(); };"),
  # el pais, la epoca y el tipo del coche no los da el motor de 360
  p.cuadro('sprite3700',1,"var _pone = setFlagStyle; setFlagStyle = function(a, b, c) { _pone(a, b, c); var v = b != undefined; mc_flag._visible = v; txt_year._visible = v; txt_style._visible = v; };"),
  # los de PC no usan las imagenes x360_RS_Clic y x360_LS_Clic, que nombra la wiki (ver PRECARGA)
  [p.trae(p.de360,p.exp[n],p.de360.exp[n]) for n in ('RS_Clic_Multi','LS_Clic_Multi')]),
 'common\\libhighres':lambda p:p.init('IT.Common.AS.ITCarItem',CARTA),
 # reparar desde el tuneador tampoco
 'menus\\sp_autoequip':lambda p:p.cuadro('sprite499',1,"""var _barra = openButtonBar; openButtonBar = function(id) { _barra(id); button_bar.setButtonBar(2, 'Cancel', '$Close', 'Valid', '$AutoEquip'); if (id == 'no_equip') button_bar.lockButton('Valid'); };
 onPressedX = function() {};"""),
 # el mapa de 360 no tiene los filtros de Calling All Units ni de la Cumbre; openFilterTool mira el numero que tenian los demas en PC
 # coleccion: 360 no tiene los modos estandar/exotico/policia ni los filtros nuevos; con ese boton el motor abre openSort, que en la de PC quedo sin sus lineas
 'menus\\hudheadquarter':lambda p:p.texto('$Filters','$Sort').trae(p.de360,276,291).trae(p.de360,279,296).cuadro('sprite280',1,"var _lineas = initParameters; initParameters = function() { _lineas(); pc0.title.param_title = '$SortByDate'; };").cuadro('raiz',1,"""_root.CollectionDisplayMode = 'standard'; Key.removeListener(keyListener); openFilters = function() {};
 openCollectionMode = function() { if (_root.pageNumber > 1) initPageMouseFunction(true); else initPageMouseFunction(false); };"""),
 # opciones que solo tiene el motor de PC
 'menus\\sp_options':lambda p:p.cuadro('sprite159',1,"""var _crea = createOptionList; createOptionList = function() { _crea(); var t = _root.fullOptionsList, j = 0, k = 0, n = [];
  for (j = 0; j < t.length; j++) { n = []; for (k = 0; k < t[j].length; k++) if ('|$DisplayPlayerTagsFR|$EnableProfanityFilter|$FontSizeChat|$MouseAlwaysVisible|$ReceiveChaseRacerNotifs|$ReceiveChasePoliceNotifs|$ReceiveFRActivitiesNotifs|$CarSoundsVolume|$CockpitAngleSensitivity|$Controller_type|'.indexOf('|' + t[j][k].l_name + '|') < 0) n.push(t[j][k]); t[j] = n; } };
 if (_root.fullOptionsList != undefined) createOptionList();"""),
 # estadisticas: PC las pone en arbol con el numero del padre y el motor de 360 da su nombre
 'menus\\pm_stats':lambda p:p.init('IT.Common.AS.Lists.ITTreeStat',ARBOL%('ITTreeStat','setStatsMenu')),
 # la lista de la wiki, igual
 # y sin el boton de la ayuda de Xbox
 'menus\\sp_tutorial':lambda p:p.init('IT.Common.AS.Lists.ITTreeWiki',ARBOL%('ITTreeWiki','setWikiMenu')).cuadro('App_Tutorial',1,"""var _barra = openButtonBar; openButtonBar = function(id) { _barra(id);
 var v = id == 'folder_show' ? '$Show' : id == 'folder_hide' ? '$Hide' : id == 'file' ? '$OK' : '';
 if (v != '') button_bar.setButtonBar(2, 'Cancel', '$Back', 'Valid', v);
 else if (id == 'only_Close') button_bar.setButtonBar(1, 'Cancel', '$Close');
 else if (id == 'wiki_page' || id == 'wiki_page_video') button_bar.setButtonBar(1, 'Cancel', '$Back');
 else if (id == 'medium') button_bar.setButtonBar(2, 'Cancel', '$Close', 'Help', '$OpenFullSize'); };"""),
 # garaje movil: el motor de 360 da los coches en setCarList, repartidos en 7 filtros. Las motos y las preparaciones de Wild Run van entre los «de serie»:
 # se reparten aqui en los suyos con lo que dice garaje.cpp en setCarFam (una letra por coche). Queda fuera la policia
 'menus\\sp_missiondiary':lambda p:(p.init('IT.Common.AS.Lists.TabListBase',"""var _tl = IT.Common.AS.Lists.TabListBase.prototype;
  if (_tl._fuente == undefined) { _tl._fuente = _tl._updateDataSource; _tl._updateDataSource = function() { if (this.diaryType == 'car') { this._dataProviderName = '_root.setCarList';
   var L = _root.setCarList, F = _root.setCarFam, R = [], i = 0, k = 0, q = null, f = ''; if (L.length == 7 && F != undefined) {
    for (k = 0; k < 7; k++) { q = []; for (i = 0; i < L[k].length; i++) if (k != 1 || _root.OnlyOneDress || F.charAt(L[k][i].l_index) == '-') q.push(L[k][i]); R.push(q); }
    for (k = 0; k < 4; k++) { f = 'BDMG'.charAt(k); q = []; for (i = 0; i < L[0].length; i++) if (F.charAt(L[0][i].l_index) == f) q.push(L[0][i]); R.push(q); }
    _root.setCarList = R; } }
   this._fuente(); }; }"""),
  p.cuadro('sprite242',1,"""var _filtros = setFilters; setFilters = function() { _filtros(); if (list_master.diaryType == 'car') { var _l = _root.setFilters, _q = [], _i = 0, _m = null;
  for (_i = 0; _i < _l.length; _i++) if (_l[_i].f_id == 'bike') _m = _l[_i]; else if (_l[_i].f_id != 'police') { _q.push(_l[_i]); if (_l[_i].f_id == 'racing' && _m != null) _q.push(_m); }
  _root.setFilters = _q; if (_root.OnlyOneDress && list_master.FORCED_TAB > 3) list_master.FORCED_TAB = list_master.FORCED_TAB - 2;
  _root.CurFilterNum = list_master.CURRENT_TAB; _root.CurFilterId = _root.setFilters[_root.CurFilterNum].f_id; _root.CurFilterName = _root.setFilters[_root.CurFilterNum].f_name; D_filters.txt.cart.txt.text = _root.CurFilterName;
  if (!_root.OnlyOneDress) _root.NbFilter = _root.setFilters.length; } };"""),
  # sin ninguno de Wild Run, el aviso normal (el suyo manda a jugar en la Cumbre, que aqui no esta); y sus datos, que son los de un coche de serie, en el recuadro de serie
  p.cuadro('sprite71',1,EXOTICO+"var _vacia = onHandle_EmptyList; onHandle_EmptyList = function(a, b) { _vacia(a, b); if (_exotico(_root.CurFilterId)) msg.txt_empty.text = '$NoCar'; };"),
  *(p.cuadro('sprite71',n,"if (_exotico(_root.CurFilterId)) msg.txt_empty.text = '$NoCar';") for n in(66,78)),
  p.cuadro('sprite221',1,EXOTICO+"""function _deserie(f, a, b, c) { var d = _root.CurDress; if (_exotico(d)) { _root.CurDress = 'fullstock'; f(a, b, c); _root.CurDress = d; car.dress_ic.gotoAndStop(d); } else f(a, b, c); }
  var _ve = setDetailVisibility, _pon = setDetails; setDetailVisibility = function(a, b, c) { _deserie(_ve, a, b, c); }; setDetails = function(a, b, c) { _deserie(_pon, a, b, c); };""")),
 'menus\\hudggmap':lambda p:p.cuadro('raiz',1,quita('_root.setFilters','f_id','cau','summit')+""" for (_i = 0; _i < _q.length; _i++) if (_q[_i].f_id == 'faction') _q[_i].f_name = '$FactionMissions'; _root.CurFilterId = _root.setFilters[_root.CurFilterNum].f_id; _root.CurFilterName = _root.setFilters[_root.CurFilterNum].f_name;
 var _filtro = openFilterTool; openFilterTool = function() { var n = _root.CurFilterNum; if (n > 1) _root.CurFilterNum = n + 2; _filtro(); _root.CurFilterNum = n; };"""),
 'menus\\hudprofilemenu':lambda p:p.cuadro('raiz',33,quita('setRootMenu','icn','community','summit','leagues','challenges','wall','leaderboards')+"""
 if (_root.IsMyProfile && !_root.FactionUnlocked) setRootMenu.push({txt: '$Faction', icn: 'faction', lock: '_root.FactionLocked', news: '_root.FactionNews'});"""),
 'widgets\\unitrewardfinal':lambda p:(p.cuadro('raiz',1,FINAL),p.cuadro('sprite754',1,FINAL_FIN),
  p.cuadro('sprite754',9,"if (_root.CurDifficulty == 'red') { MissionTitle.Tips.gotoAndStop('Impossible'); MissionTitle.difficulty.gotoAndStop('Impossible'); }"),
  p.cuadro('sprite752',1,"var _anima = startAnimation; startAnimation = function() { _anima(); if (_root.MissionSuccess) _parent._xp(); };"),
  p.cuadro('sprite395',1,"var _pola = openPola; openPola = function() { if (_currentStepAnimString == 'open_pola') _pola(); else if (_currentStepAnimString == 'open_part') nextPartStep(); };"),
  p.cuadro('sprite759',1,"var _pieza = openPart; openPart = function() { var c = part_screen.part.carItem; c.RARITY = c.val_rarity; c.show = function() { _root._muestra(this); }; _pieza(); };")),
}
def faltan(p,x360,pc,pelis):
    """lo que la pelicula p trae de otras y no lo exportan las que habra en el juego"""
    r=set()
    for u in {u for u,_ in p.importa()}:
        n='common\\'+u.replace('/','\\').split('\\')[-1][:-4].lower() if 'common' in u.lower() or u.lower()=='lib.swf' else 'menus\\'+u.split('/')[-1][:-4].lower(); k=clave(f'ui\\it\\{n}.bwf'); b=pc.lee(k) if n in pelis else x360.lee(k); e=Pelicula(b).exp if b else {}
        r|={(u,s) for v,s in p.importa() if v==u and s not in e}
    return r
xbt=lambda i:'ui\\generatedtextures\\'+i[:-4]+'.xbt'
def mide(b): v,=struct.unpack_from('>I',b,76); return ((v&0x1fff)+1)*((v>>13&0x1fff)+1)   # puntos de una imagen de 360
# Imagenes de PC que en 360 se llaman igual, tienen otro dibujo y las usa tambien alguna pelicula que se queda como estaba: {nombre nuevo (igual de largo): nombre en PC}
CAMBIA={'texturp.dds':'texture.dds'}
# Botones de Xbox One que PC usa y 360 no tiene: con el dibujo de los que ya cambia botones_nintendo.py (+ y -)
BOTONES={'x360_Menu.dds':'x360_start.dds','x360_View.dds':'x360_back.dds'}
def junta(pc,pelis,hay,escala=1.,x360=None):
    """{HASH: bytes} de esas peliculas y de sus imagenes: las que faltan en 360 (hay: claves que ya estan), las propias de la pelicula (PELICULA_Inn: en 360 el mismo nombre es otro dibujo) y las compartidas que en 360 son mas pequenas"""
    r={}
    for p in pelis:
        k=clave(f'ui\\it\\{p}.bwf'); b=pc.lee(k)
        if b is None: print('no esta en PC:',p); continue
        q=Pelicula(salta(b,SALTOS.get(p,()))); f=faltan(q,x360,pc,pelis) if x360 else set()
        if f: print(p,'sin',', '.join(sorted(s for _,s in f))); q.sin(f)
        if p in ARREGLOS: q.de360=Pelicula(x360.lee(k)) if x360 and k in hay else None; ARREGLOS[p](q)
        b=q.bytes()
        for n,v in CAMBIA.items(): b=b.replace(bytes([len(v)])+v.encode(),bytes([len(n)])+n.encode())
        # el motor (828C7CB8) toma cualquier imagen con 'sp_radio', 'pm_stats'... en minusculas por la propia pelicula: en 360 van en mayusculas
        b=re.sub(rb'((?:sp|pm)_[a-z]+)(?=_I[0-9A-F]+\.dds)',lambda q:q[1].upper(),b)
        r[k]=b; I=imagenes(b); n=m=0
        for i,w,h in I:
            c=clave(xbt(i)); x=pc.lee(clave(xbt(CAMBIA.get(i,i)))); de=c in hay
            if c in r: continue
            if x360 and i in BOTONES: r[c]=x360.lee(clave(xbt(BOTONES[i]))); continue
            if x is None: print('  falta la imagen',i); continue
            if de and i.lower().startswith('x360_'): continue          # los botones de Nintendo del port
            x=pasa(x,escala)
            if de and not re.match(re.escape(p.split('\\')[-1])+r'_I[0-9A-F]+\.dds$',i,re.I) and x360 and mide(x360.lee(c))>=mide(x): continue
            r[c]=x; n+=not de; m+=de
        print(f'{p}: {len(b)} bytes, {len(I)} imagenes, {n} nuevas y {m} cambiadas')
    return r
def todo(pc,hay,escala,x360):
    """el marcador, los menus y los tableros digitales de las motos (pc_tablero.py)"""
    import pc_tablero as B
    r=junta(pc,PELIS,hay,escala,x360); r.update(B.tableros(pc,set(hay)|set(r),B.cuales())); return r
if __name__=='__main__':
    d,o,s=sys.argv[1:4]; pc=Pc(d); a=indice(o)[1],float(os.environ.get('ESCALA',ESCALA)),Pc(os.path.dirname(o),(os.path.basename(o)[:-4],)); r=junta(pc,sys.argv[4:],*a) if sys.argv[4:] else todo(pc,*a)
    os.makedirs(os.path.dirname(s),exist_ok=True); cambia(o,s,r,anade=True,comprime=comprime,comprime_mas=True); print(len(r),'archivos,',sum(map(len,r.values())),'bytes ->',s)
