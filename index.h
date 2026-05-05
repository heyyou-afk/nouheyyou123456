import React, { useState, useEffect, useCallback } from 'react';
import { initializeApp } from 'firebase/app';
import { 
  getFirestore, doc, setDoc, getDoc, onSnapshot, updateDoc 
} from 'firebase/firestore';
import { 
  getAuth, signInAnonymously, onAuthStateChanged, signInWithCustomToken 
} from 'firebase/auth';
import { 
  Users, X, Crown, ShieldAlert, RefreshCw, Ban, PlusCircle, LayoutGrid, AlertCircle
} from 'lucide-react';

// --- Firebase 配置解析 ---
// 環境會自動注入 __firebase_config，這裡確保解析失敗時有基礎保護
let firebaseConfig = {};
try {
  firebaseConfig = JSON.parse(__firebase_config);
} catch (e) {
  console.error("Firebase Config 解析失敗");
}

const app = initializeApp(firebaseConfig);
const auth = getAuth(app);
const db = getFirestore(app);
const appId = typeof __app_id !== 'undefined' ? __app_id : 'nou-star-battle';

// --- 遊戲常數 ---
const COLORS = ['red', 'blue', 'green', 'yellow'];
const VALUES = ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'SKIP', 'REV', '+2'];
const COLOR_CLASSES = {
  red: 'from-red-500 to-red-600',
  blue: 'from-blue-500 to-blue-600',
  green: 'from-green-500 to-green-600',
  yellow: 'from-yellow-400 to-yellow-500',
};

// --- 工具函數 ---
const generateCard = () => ({
  id: Math.random().toString(36).substr(2, 9),
  color: COLORS[Math.floor(Math.random() * COLORS.length)],
  value: VALUES[Math.floor(Math.random() * VALUES.length)],
});

const generateRoomId = () => Math.floor(100000 + Math.random() * 900000).toString();

const App = () => {
  const [user, setUser] = useState(null);
  const [authError, setAuthError] = useState(null);
  const [room, setRoom] = useState(null); 
  const [roomId, setRoomId] = useState('');
  const [view, setView] = useState('menu'); 
  const [myHand, setMyHand] = useState([]);
  const [previewCard, setPreviewCard] = useState(null);

  // 1. 初始化身份驗證 (遵循 RULE 3)
  useEffect(() => {
    const initAuth = async () => {
      try {
        if (typeof __initial_auth_token !== 'undefined' && __initial_auth_token) {
          await signInWithCustomToken(auth, __initial_auth_token);
        } else {
          await signInAnonymously(auth);
        }
      } catch (err) {
        console.error("Auth Error:", err);
        setAuthError(err.message);
      }
    };
    initAuth();
    const unsubscribe = onAuthStateChanged(auth, (u) => {
      if (u) {
        setUser(u);
        setAuthError(null);
      }
    });
    return () => unsubscribe();
  }, []);

  // 2. 監聽房間狀態 (遵循 RULE 1 & 2)
  useEffect(() => {
    if (!user || !roomId || view === 'menu') return;

    const roomRef = doc(db, 'artifacts', appId, 'public', 'data', 'rooms', roomId);
    const unsubscribe = onSnapshot(roomRef, (docSnap) => {
      if (docSnap.exists()) {
        const data = docSnap.data();
        setRoom(data);
        setMyHand(data.players?.[user.uid]?.hand || []);
      } else {
        if (view !== 'menu') setView('menu');
      }
    }, (err) => {
      console.error("Firestore 監聽失敗:", err);
    });

    return () => unsubscribe();
  }, [user, roomId, view]);

  // --- 遊戲操作 ---

  const createRoom = async (mode) => {
    if (!user) return;
    const newRoomId = generateRoomId();
    const initialHand = Array.from({ length: 7 }, generateCard);
    const initialDiscard = generateCard();

    const roomData = {
      id: newRoomId,
      host: user.uid,
      mode: mode,
      status: 'playing',
      turn: user.uid,
      direction: 1,
      discardPile: initialDiscard,
      players: {
        [user.uid]: {
          uid: user.uid,
          name: `玩家${user.uid.slice(0,3)}`,
          hand: initialHand,
          isBot: false
        }
      },
      playerOrder: [user.uid]
    };

    if (mode === 'solo') {
      const bots = ["AI 星爵", "AI 嘉摩拉", "AI 格魯特"];
      bots.forEach((name, i) => {
        const botId = `bot_${i}`;
        roomData.players[botId] = {
          uid: botId,
          name: name,
          hand: Array.from({ length: 7 }, generateCard),
          isBot: true
        };
        roomData.playerOrder.push(botId);
      });
    }

    try {
      await setDoc(doc(db, 'artifacts', appId, 'public', 'data', 'rooms', newRoomId), roomData);
      setRoomId(newRoomId);
      setView('game');
    } catch (err) {
      console.error("創建房間失敗:", err);
    }
  };

  const joinRoom = async () => {
    if (!user || !roomId) return;
    const roomRef = doc(db, 'artifacts', appId, 'public', 'data', 'rooms', roomId);
    try {
      const snap = await getDoc(roomRef);
      if (snap.exists()) {
        const data = snap.data();
        const updatedPlayers = { ...data.players };
        updatedPlayers[user.uid] = {
          uid: user.uid,
          name: `玩家${user.uid.slice(0,3)}`,
          hand: Array.from({ length: 7 }, generateCard),
          isBot: false
        };
        const newOrder = data.playerOrder.includes(user.uid) ? data.playerOrder : [...data.playerOrder, user.uid];
        await updateDoc(roomRef, { players: updatedPlayers, playerOrder: newOrder });
        setView('game');
      }
    } catch (err) {
      console.error("加入失敗:", err);
    }
  };

  // --- UI 組件 ---

  if (authError) {
    return (
      <div className="min-h-screen bg-[#050507] text-white flex flex-col items-center justify-center p-6">
        <div className="bg-red-500/10 border border-red-500/50 p-8 rounded-3xl max-w-md w-full text-center">
          <AlertCircle size={48} className="text-red-500 mx-auto mb-4" />
          <h2 className="text-2xl font-bold mb-2">連線異常</h2>
          <p className="text-gray-400 text-sm mb-6">登入錯誤: {authError}</p>
          <button 
            onClick={() => window.location.reload()}
            className="w-full py-3 bg-red-500 rounded-xl font-bold hover:bg-red-600 transition-colors"
          >
            手動重試
          </button>
        </div>
      </div>
    );
  }

  if (view === 'menu') {
    return (
      <div className="min-h-screen bg-[#050507] text-white flex flex-col items-center justify-center p-6 font-sans overflow-hidden">
        <div className="text-center mb-16 relative">
          <h1 className="text-8xl font-black italic tracking-tighter text-transparent bg-clip-text bg-gradient-to-b from-white to-gray-600">NOU!</h1>
          <p className="text-blue-400 font-mono tracking-[0.5em] text-xs uppercase mt-2">終極繁體中文版</p>
        </div>

        <div className="grid grid-cols-1 md:grid-cols-2 gap-6 w-full max-w-2xl">
          <div className="bg-white/5 border border-white/10 p-8 rounded-3xl hover:bg-white/10 transition-all group">
            <div className="flex items-center gap-3 mb-6">
              <Users className="text-blue-400" size={24} />
              <h3 className="text-xl font-bold italic">聯機對戰</h3>
            </div>
            <input 
              type="text" 
              placeholder="輸入 6 位房號" 
              className="w-full bg-black/40 border border-white/10 rounded-xl p-4 mb-4 text-center font-mono tracking-widest focus:border-blue-500 outline-none"
              value={roomId}
              onChange={(e) => setRoomId(e.target.value)}
            />
            <button 
              onClick={joinRoom}
              className="w-full py-4 bg-blue-600 rounded-xl font-bold hover:bg-blue-500 shadow-lg shadow-blue-900/20"
            >
              加入房間
            </button>
          </div>

          <div className="bg-white/5 border border-white/10 p-8 rounded-3xl hover:bg-white/10 transition-all">
            <div className="flex items-center gap-3 mb-6">
              <ShieldAlert className="text-purple-400" size={24} />
              <h3 className="text-xl font-bold italic">電腦練習</h3>
            </div>
            <div className="grid grid-cols-1 gap-3">
              <button 
                onClick={() => createRoom('solo')}
                className="py-4 bg-gradient-to-r from-purple-600 to-blue-600 rounded-xl font-bold hover:opacity-90"
              >
                1 VS 3 亂門
              </button>
              <button 
                onClick={() => createRoom('multi')}
                className="py-4 bg-white/5 border border-white/10 rounded-xl font-bold hover:bg-white/10"
              >
                創建新房間
              </button>
            </div>
          </div>
        </div>
        <p className="mt-12 text-gray-600 text-[10px] tracking-widest uppercase">Vercel 部署專用修正版本</p>
      </div>
    );
  }

  return (
    <div className="min-h-screen bg-[#0a0a0c] text-white flex flex-col overflow-hidden">
      {/* 頂部狀態欄 */}
      <div className="p-4 flex justify-between items-center bg-black/50 border-b border-white/5 backdrop-blur-md">
        <div className="flex items-center gap-4">
          <div className="px-4 py-1.5 bg-white/5 rounded-full border border-white/10 text-[10px] font-mono tracking-widest uppercase flex items-center gap-2">
            <LayoutGrid size={12} className="text-blue-400" /> ROOM: #{roomId}
          </div>
          <div className={`px-4 py-1.5 rounded-full text-[10px] font-bold flex items-center gap-2 ${room?.turn === user?.uid ? 'bg-blue-600 shadow-lg shadow-blue-500/20' : 'bg-gray-800 text-gray-500'}`}>
            <Crown size={12} />
            {room?.turn === user?.uid ? '輪到你了' : '等待對方...'}
          </div>
        </div>
        <button onClick={() => setView('menu')} className="p-2 hover:bg-red-500/20 rounded-lg text-gray-500 hover:text-red-400 transition-colors"><X size={20} /></button>
      </div>

      {/* 遊戲主區域 */}
      <div className="flex-1 relative flex items-center justify-center">
        {/* 對手資訊 */}
        <div className="absolute top-10 flex gap-12">
          {room?.playerOrder?.filter(id => id !== user?.uid).map(id => (
            <div key={id} className={`flex flex-col items-center gap-2 transition-all ${room.turn === id ? 'scale-110 opacity-100' : 'opacity-40'}`}>
              <div className={`w-14 h-14 rounded-2xl border-2 flex items-center justify-center bg-gray-900 ${room.turn === id ? 'border-blue-500 shadow-lg shadow-blue-500/20' : 'border-white/10'}`}>
                <span className="text-[10px] font-bold">{room.players?.[id]?.isBot ? 'AI' : 'P'}</span>
              </div>
              <span className="text-[10px] font-medium text-gray-400">{room.players?.[id]?.name}</span>
              <div className="flex -space-x-1">
                {Array.from({ length: Math.min(room.players?.[id]?.hand?.length || 0, 4) }).map((_, i) => (
                  <div key={i} className="w-2.5 h-4 bg-gray-600 rounded-sm border border-black/50" />
                ))}
              </div>
            </div>
          ))}
        </div>

        {/* 棄牌堆與抽牌堆 */}
        <div className="flex items-center gap-16">
          <div className="relative group cursor-pointer">
            <div className="w-24 h-36 rounded-2xl bg-gray-800 border border-white/10 flex items-center justify-center shadow-2xl transition-transform group-hover:-translate-y-1">
              <div className="w-18 h-28 rounded-lg bg-gradient-to-br from-gray-700 to-gray-900 border border-white/5" />
            </div>
          </div>

          <div className="relative">
            {room?.discardPile && (
              <div className={`w-24 h-36 rounded-2xl bg-gradient-to-br ${COLOR_CLASSES[room.discardPile.color]} border-2 border-white/20 p-3 flex flex-col justify-between shadow-2xl relative z-10`}>
                <span className="text-xs font-black">{room.discardPile.value}</span>
                <div className="flex-1 flex items-center justify-center">
                  <span className="text-3xl font-black italic">{room.discardPile.value}</span>
                </div>
                <span className="text-xs font-black rotate-180 self-end">{room.discardPile.value}</span>
              </div>
            )}
            <div className={`absolute -inset-6 border-2 border-dashed rounded-full animate-[spin_15s_linear_infinite] transition-colors ${room?.direction === 1 ? 'border-blue-500/20' : 'border-red-500/20 animate-[spin_15s_linear_infinite_reverse]'}`} />
          </div>
        </div>
      </div>

      {/* 玩家手牌區域 */}
      <div className="h-64 relative flex justify-center items-end pb-12">
        <div className="flex -space-x-8 px-12">
          {myHand.map((card, idx) => (
            <div 
              key={card.id}
              className={`w-24 h-36 rounded-2xl bg-gradient-to-br ${COLOR_CLASSES[card.color]} border-2 border-white/20 p-3 flex flex-col justify-between shadow-xl cursor-pointer transition-all hover:-translate-y-8 hover:z-50 active:scale-95 ${room?.turn !== user?.uid && 'opacity-60 grayscale-[0.5]'}`}
              style={{ transform: `rotate(${(idx - (myHand.length - 1) / 2) * 4}deg)` }}
            >
              <span className="text-xs font-black">{card.value}</span>
              <div className="flex-1 flex items-center justify-center">
                <span className="text-3xl font-black italic">{card.value}</span>
              </div>
              <span className="text-xs font-black rotate-180 self-end">{card.value}</span>
            </div>
          ))}
        </div>
      </div>
    </div>
  );
};

export default App;
