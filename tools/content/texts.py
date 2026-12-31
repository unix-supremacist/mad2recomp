"""Texts the packs add, per language. Missing languages fall back to ENGLISH."""
CHEATS = [   # shop order: (StringInfo suffix, global key of the variable, texts)
    ('Infinite_Sprint',), ('Invuln_Alex',), ('Invuln_Gloria',), ('Invuln_Marty',), ('Peppers',), ('Giant_Frogs',), ('Swim_Backwards',), ('Invisible_NYP',),
    ('Fast_Mangoes',), ('Super_Mangoes',), ('Penguin_Projectiles',), ('Super_Buttbounce',), ('Melmans_Trash',), ('Song_Skip',), ('Upwarp',)]
CHEATS = [c[0] for c in CHEATS]
NEW = {      # new shop items
    'Mirror_Mode': {'ENGLISH': 'Mirror Mode', 'FRENCH': 'Mode miroir', 'GERMAN': 'Spiegelmodus', 'ITALIAN': 'Modalità specchio', 'SPANISH': 'Modo espejo', 'DUTCH': 'Spiegelmodus', 'SWEDISH': 'Spegelläge', 'CZECH': 'Zrcadlový režim', 'POLISH': 'Tryb lustrzany', 'RUSSIAN': 'Зеркальный режим'},
    'Character_Switch': {'ENGLISH': 'Character Switch', 'FRENCH': 'Changer de personnage', 'GERMAN': 'Figurenwechsel', 'ITALIAN': 'Cambio personaggio', 'SPANISH': 'Cambio de personaje', 'DUTCH': 'Personagewissel', 'SWEDISH': 'Byt figur', 'CZECH': 'Změna postavy', 'POLISH': 'Zmiana postaci', 'RUSSIAN': 'Смена героя'},
    'Coin_Magnet': {'ENGLISH': 'Coin Magnet', 'FRENCH': 'Aimant à pièces', 'GERMAN': 'Münzmagnet', 'ITALIAN': 'Calamita per monete', 'SPANISH': 'Imán de monedas', 'DUTCH': 'Muntenmagneet', 'SWEDISH': 'Myntmagnet', 'CZECH': 'Magnet na mince', 'POLISH': 'Magnes na monety', 'RUSSIAN': 'Магнит для монет'},
    'Monkey_Magnet': {'ENGLISH': 'Monkey Magnet', 'FRENCH': 'Aimant à singes', 'GERMAN': 'Affenmagnet', 'ITALIAN': 'Calamita per scimmie', 'SPANISH': 'Imán de monos', 'DUTCH': 'Apenmagneet', 'SWEDISH': 'Apmagnet', 'CZECH': 'Magnet na opice', 'POLISH': 'Magnes na małpy', 'RUSSIAN': 'Магнит для обезьян'},
    'Give_Coins': {'ENGLISH': 'Give Coins', 'FRENCH': 'Donner des pièces', 'GERMAN': 'Münzen geben', 'ITALIAN': 'Dai monete', 'SPANISH': 'Dar monedas', 'DUTCH': 'Munten geven', 'SWEDISH': 'Ge mynt', 'CZECH': 'Dát mince', 'POLISH': 'Daj monety', 'RUSSIAN': 'Дать монеты'},
    'Durian_Magnet': {'ENGLISH': 'Durian Magnet', 'FRENCH': 'Aimant à durians', 'GERMAN': 'Durianmagnet', 'ITALIAN': 'Calamita per durian', 'SPANISH': 'Imán de durianes', 'DUTCH': 'Doerianmagneet', 'SWEDISH': 'Durianmagnet', 'CZECH': 'Magnet na duriany', 'POLISH': 'Magnes na duriany', 'RUSSIAN': 'Магнит для дурианов'},
    'Cub_Magnet': {'ENGLISH': 'Cub Magnet', 'FRENCH': 'Aimant à lionceaux', 'GERMAN': 'Löwenbabymagnet', 'ITALIAN': 'Calamita per cuccioli', 'SPANISH': 'Imán de cachorros', 'DUTCH': 'Welpenmagneet', 'SWEDISH': 'Ungmagnet', 'CZECH': 'Magnet na lvíčata', 'POLISH': 'Magnes na lwiątka', 'RUSSIAN': 'Магнит для львят'},
    'Fruit_Magnet': {'ENGLISH': 'Fruit Magnet', 'FRENCH': 'Aimant à fruits', 'GERMAN': 'Obstmagnet', 'ITALIAN': 'Calamita per frutta', 'SPANISH': 'Imán de frutas', 'DUTCH': 'Fruitmagneet', 'SWEDISH': 'Fruktmagnet', 'CZECH': 'Magnet na ovoce', 'POLISH': 'Magnes na owoce', 'RUSSIAN': 'Магнит для фруктов'},
    'Coin_Repulser': {'ENGLISH': 'Coin Repulser', 'FRENCH': 'Repousse-pièces', 'GERMAN': 'Münzabstoßer', 'ITALIAN': 'Repulsore di monete', 'SPANISH': 'Repulsor de monedas', 'DUTCH': 'Muntenafstoter', 'SWEDISH': 'Myntavstötare', 'CZECH': 'Odpuzovač mincí', 'POLISH': 'Odpychacz monet', 'RUSSIAN': 'Отталкиватель монет'},
    'Monkey_Repulser': {'ENGLISH': 'Monkey Repulser', 'FRENCH': 'Repousse-singes', 'GERMAN': 'Affenabstoßer', 'ITALIAN': 'Repulsore di scimmie', 'SPANISH': 'Repulsor de monos', 'DUTCH': 'Apenafstoter', 'SWEDISH': 'Apavstötare', 'CZECH': 'Odpuzovač opic', 'POLISH': 'Odpychacz małp', 'RUSSIAN': 'Отталкиватель обезьян'},
    'Durian_Repulser': {'ENGLISH': 'Durian Repulser', 'FRENCH': 'Repousse-durians', 'GERMAN': 'Durianabstoßer', 'ITALIAN': 'Repulsore di durian', 'SPANISH': 'Repulsor de durianes', 'DUTCH': 'Doerianafstoter', 'SWEDISH': 'Durianavstötare', 'CZECH': 'Odpuzovač durianů', 'POLISH': 'Odpychacz durianów', 'RUSSIAN': 'Отталкиватель дурианов'},
    'Cub_Repulser': {'ENGLISH': 'Cub Repulser', 'FRENCH': 'Repousse-lionceaux', 'GERMAN': 'Löwenbabyabstoßer', 'ITALIAN': 'Repulsore di cuccioli', 'SPANISH': 'Repulsor de cachorros', 'DUTCH': 'Welpenafstoter', 'SWEDISH': 'Ungavstötare', 'CZECH': 'Odpuzovač lvíčat', 'POLISH': 'Odpychacz lwiątek', 'RUSSIAN': 'Отталкиватель львят'},
    'Fruit_Repulser': {'ENGLISH': 'Fruit Repulser', 'FRENCH': 'Repousse-fruits', 'GERMAN': 'Obstabstoßer', 'ITALIAN': 'Repulsore di frutta', 'SPANISH': 'Repulsor de frutas', 'DUTCH': 'Fruitafstoter', 'SWEDISH': 'Fruktavstötare', 'CZECH': 'Odpuzovač ovoce', 'POLISH': 'Odpychacz owoców', 'RUSSIAN': 'Отталкиватель фруктов'},
    'Marty_Kick': {'ENGLISH': "Marty's Kick", 'FRENCH': 'Coup de sabot de Marty', 'GERMAN': 'Martys Tritt', 'ITALIAN': 'Calcio di Marty', 'SPANISH': 'Patada de Marty', 'DUTCH': "Marty's trap", 'SWEDISH': 'Martys spark', 'CZECH': 'Martyho kopanec', 'POLISH': 'Kopniak Marty\'ego', 'RUSSIAN': 'Удар Марти'},
    'Skip_Monkeys': {'ENGLISH': 'Skip Monkey Scenes', 'FRENCH': 'Passer les scènes de singe', 'GERMAN': 'Affenszenen auslassen', 'ITALIAN': 'Salta scene scimmie', 'SPANISH': 'Saltar escenas de monos', 'DUTCH': 'Apenscènes overslaan', 'SWEDISH': 'Hoppa över apscener', 'CZECH': 'Přeskočit scény s opicemi', 'POLISH': 'Pomiń sceny z małpami', 'RUSSIAN': 'Без сцен с обезьянами'},
    'Mort_Mangoes': {'ENGLISH': 'Mort Projectiles', 'FRENCH': 'Projectiles Mort', 'GERMAN': 'Mort-Geschosse', 'ITALIAN': 'Proiettili Mort', 'SPANISH': 'Proyectiles Mort', 'DUTCH': 'Mort-projectielen', 'SWEDISH': 'Mort-projektiler', 'CZECH': 'Střely Mort', 'POLISH': 'Pociski Mort', 'RUSSIAN': 'Снаряды-Морты'},
    'Alex_Claws': {'ENGLISH': "Alex's Claws", 'FRENCH': "Griffes d'Alex", 'GERMAN': 'Alex\' Krallen', 'ITALIAN': 'Artigli di Alex', 'SPANISH': 'Garras de Alex', 'DUTCH': 'Klauwen van Alex', 'SWEDISH': 'Alex klor', 'CZECH': 'Alexovy drápy', 'POLISH': 'Pazury Alexa', 'RUSSIAN': 'Когти Алекса'},
    'Free_Cam': {'ENGLISH': 'Free Camera', 'FRENCH': 'Caméra libre', 'GERMAN': 'Freie Kamera', 'ITALIAN': 'Telecamera libera', 'SPANISH': 'Cámara libre', 'DUTCH': 'Vrije camera', 'SWEDISH': 'Fri kamera', 'CZECH': 'Volná kamera', 'POLISH': 'Swobodna kamera', 'RUSSIAN': 'Свободная камера'},
    'Photo_Album': {'ENGLISH': 'Photo Album', 'FRENCH': 'Album photo', 'GERMAN': 'Fotoalbum', 'ITALIAN': 'Album fotografico', 'SPANISH': 'Álbum de fotos', 'DUTCH': 'Fotoalbum', 'SWEDISH': 'Fotoalbum', 'CZECH': 'Fotoalbum', 'POLISH': 'Album ze zdjęciami', 'RUSSIAN': 'Фотоальбом'},
    'Stop_72': {'ENGLISH': 'Ball Speed', 'FRENCH': 'Balle rapide', 'GERMAN': 'Ball schneller', 'ITALIAN': 'Palla veloce', 'SPANISH': 'Bola rápida', 'DUTCH': 'Bal sneller', 'SWEDISH': 'Snabb boll', 'CZECH': 'Rychlý míček', 'POLISH': 'Szybka piłka', 'RUSSIAN': 'Быстрый мяч'},
    'Stop_Now': {'ENGLISH': 'Ball Stop', 'FRENCH': 'Arrêt de balle', 'GERMAN': 'Ball stoppen', 'ITALIAN': 'Ferma palla', 'SPANISH': 'Parar bola', 'DUTCH': 'Bal stoppen', 'SWEDISH': 'Stoppa bollen', 'CZECH': 'Zastavit míček', 'POLISH': 'Stop piłki', 'RUSSIAN': 'Стоп мяч'},
    'First_Golf': {'ENGLISH': 'First Game Mini-Golf', 'FRENCH': 'Mini-golf du premier jeu', 'GERMAN': 'Minigolf des ersten Spiels', 'ITALIAN': 'Minigolf del primo gioco', 'SPANISH': 'Minigolf del primer juego', 'DUTCH': 'Minigolf van het eerste spel', 'SWEDISH': 'Minigolf från första spelet', 'CZECH': 'Minigolf z první hry', 'POLISH': 'Minigolf z pierwszej gry', 'RUSSIAN': 'Мини-гольф первой игры'},
    'PAL_Mort': {'ENGLISH': 'Fast Mort', 'FRENCH': 'Mort rapide', 'GERMAN': 'Schneller Mort', 'ITALIAN': 'Mort veloce', 'SPANISH': 'Mort rápido', 'DUTCH': 'Snelle Mort', 'SWEDISH': 'Snabb Mort', 'CZECH': 'Rychlý Mort', 'POLISH': 'Szybki Mort', 'RUSSIAN': 'Быстрый Морт'},
    'AnimalChess_Technoblade': {'ENGLISH': 'Jungle Chess Technoblade A.I.', 'FRENCH': 'Échecs de la jungle I.A. Technoblade', 'GERMAN': "Dschungel-Schach-KI 'Technoblade'", 'ITALIAN': 'Scacchi nella giungla - I.A. Technoblade', 'SPANISH': 'IA Technoblade en Ajedrez selvático', 'DUTCH': 'Jungleschaak - Technoblade A.I.', 'SWEDISH': 'Djungelschack mot Technoblade', 'CZECH': 'Šachová divočina Technoblade A.I.', 'POLISH': 'Szachy w dżungli - SI Technoblade', 'RUSSIAN': 'Шахматный интеллект Техноблейд'},
    'Unlimited_Mangoes': {'ENGLISH': 'Unlimited Mangoes', 'FRENCH': 'Mangues illimitées', 'GERMAN': 'Unbegrenzte Mangos', 'ITALIAN': 'Mango illimitati', 'SPANISH': 'Mangos ilimitados', 'DUTCH': "Onbeperkte mango's", 'SWEDISH': 'Obegränsade mangos', 'CZECH': 'Neomezená manga', 'POLISH': 'Nielimitowane mango', 'RUSSIAN': 'Бесконечные манго'},
    'Invuln_Mort': {'ENGLISH': 'Invulnerability - Mort', 'FRENCH': 'Invulnérabilité - Mort', 'GERMAN': 'Unbesiegbarkeit - Mort', 'ITALIAN': 'Invulnerabilità - Mort', 'SPANISH': 'Mort invulnerable', 'DUTCH': 'Onschendbaar - Mort', 'SWEDISH': 'Odödlighet - Mort', 'CZECH': 'Nezranitelnost – Mort', 'POLISH': 'Nietykalność - Mort', 'RUSSIAN': 'Неуязвимость - Морт'},
    'Invuln_Melman': {'ENGLISH': 'Invulnerability - Melman', 'FRENCH': 'Invulnérabilité - Melman', 'GERMAN': 'Unbesiegbarkeit - Melman', 'ITALIAN': 'Invulnerabilità - Melman', 'SPANISH': 'Melman invulnerable', 'DUTCH': 'Onschendbaar - Melman', 'SWEDISH': 'Odödlighet - Melman', 'CZECH': 'Nezranitelnost – Melman', 'POLISH': 'Nietykalność - Melman', 'RUSSIAN': 'Неуязвимость - Мелман'},
}
NEW_COSTUMES = {}
# One cheat per character / per penguin: (word per language, name per language). The penguins are called what the game's own texts call them there.
_L = ('ENGLISH', 'FRENCH', 'GERMAN', 'ITALIAN', 'SPANISH', 'DUTCH', 'SWEDISH', 'CZECH', 'POLISH', 'RUSSIAN')
_MOVES = ('First Game {}', '{} du 1er jeu', '{} aus Teil 1', '{} del 1° gioco', '{} del 1.er juego', '{} uit deel 1', '{} från spel 1', '{} z 1. dílu', '{} z 1. części', '{} из 1-й части')      # (short: two lines in the bubbles of Toggle Cheats)
_HAT = ("{}'s Hat", 'Chapeau - {}', 'Hut - {}', 'Cappello - {}', 'Sombrero - {}', 'Hoed - {}', 'Hatt - {}', 'Klobouk - {}', 'Kapelusz - {}', 'Шляпа - {}')
MOVES = {'Alex': 'Алекс', 'Marty': 'Марти', 'Gloria': 'Глория', 'Melman': 'Мелман'}
HATS = {'Skipper': ('Skipper', 'Commandant', 'Skipper', 'Skipper', 'Skipper', 'Skipper', "Skeppar'n", 'Skipper', 'Skipper', 'Шкипер'),
        'Private': ('Private', 'Soldat', 'Private', 'Soldato', 'Soldado', 'Junior', 'Basse', 'Vojín', 'Szeregowy', 'Рядовой'),
        'Kowalski': ('Kowalski',) * 9 + ('Ковальски',), 'Rico': ('Rico',) * 9 + ('Рико',)}
for _n, _ru in MOVES.items(): NEW['Moves_' + _n] = {l: w.format(_ru if l == 'RUSSIAN' else _n) for l, w in zip(_L, _MOVES)}
for _n, _p in HATS.items(): NEW_COSTUMES['Hat_' + _n] = {l: w.format(p) for l, w, p in zip(_L, _HAT, _p)}


BALL_SLOW = {'ENGLISH': 'Ball Slow', 'FRENCH': 'Balle lente', 'GERMAN': 'Ball langsamer', 'ITALIAN': 'Palla lenta', 'SPANISH': 'Bola lenta', 'DUTCH': 'Bal trager', 'SWEDISH': 'Långsam boll', 'CZECH': 'Pomalý míček', 'POLISH': 'Wolna piłka', 'RUSSIAN': 'Медленный мяч'}      # the game's own Ball Stop: the three ball cheats have names of one kind
CHESS_AI = {lang: text for lang, text in zip(('ENGLISH', 'FRENCH', 'GERMAN', 'ITALIAN', 'SPANISH', 'DUTCH', 'SWEDISH', 'CZECH', 'POLISH', 'RUSSIAN'),
    ('Technoblade!', 'Technoblade', 'Technoblade!', 'Technoblade!', '¡Technoblade!', 'Technoblade!', 'Technoblade!', 'Technoblade!', 'Technoblade!', 'Техноблейд!'))}      # Animal Chess difficulty menu
def pick(d, lang): return d.get(lang, d['ENGLISH'])


# ---- ("&" and "[" are button pictures in the fonts) pause menu: Extras, and the checkpoints of Restart (pausepage.py)
LANGS = ('ENGLISH', 'FRENCH', 'GERMAN', 'ITALIAN', 'SPANISH', 'DUTCH', 'SWEDISH', 'CZECH', 'POLISH', 'RUSSIAN')
PAUSE = {k: dict(zip(LANGS, v)) for k, v in {
    'Lemur_Rave': ('Lemur Rave', 'Rave des lémuriens', 'Lemuren-Rave', 'Rave dei lemuri', 'Rave de lémures', 'Lemur Rave', 'Lemur Rave', 'Lemur Rave', 'Lemur Rave', 'Рейв лемуров'),      # of the first game
    'Shuffleboard': ('Shuffleboard', 'Jeu de palets', 'Shuffleboard', 'Shuffleboard', 'Shuffleboard', 'Shuffleboard', 'Shuffleboard', 'Shuffleboard', 'Shuffleboard', 'Шаффлборд'),      # of the first game
    'Shop':      ('Extras', 'Extras', 'Extras', 'Extra', 'Extras', "Extra's", 'Extra', 'Doplňky', 'Dodatki', 'Дополнения'),
    'Exit':      ('Exit', 'Quitter', 'Beenden', 'Esci', 'Salir', 'Afsluiten', 'Avsluta', 'Ukončit', 'Wyjdź', 'Выход'),
    'Cheats':    ('Cheats', 'Codes', 'Cheats', 'Trucchi', 'Trucos', 'Cheats', 'Fusk', 'Podvůdky', 'Kody', 'Коды'),
    'Alex':      ('Alex', 'Alex', 'Alex', 'Alex', 'Alex', 'Alex', 'Alex', 'Alex', 'Alex', 'Алекс'),
    'Marty':     ('Marty', 'Marty', 'Marty', 'Marty', 'Marty', 'Marty', 'Marty', 'Marty', 'Marty', 'Марти'),
    'Melman':    ('Melman', 'Melman', 'Melman', 'Melman', 'Melman', 'Melman', 'Melman', 'Melman', 'Melman', 'Мелман'),
    'Gloria':    ('Gloria', 'Gloria', 'Gloria', 'Gloria', 'Gloria', 'Gloria', 'Gloria', 'Gloria', 'Gloria', 'Глория'),
    'Mort':      ('Mort', 'Mort', 'Mort', 'Mort', 'Mort', 'Mort', 'Mort', 'Mort', 'Mort', 'Морт'),
    'Cosmetics': ('Cosmetics', 'Cosmétiques', 'Kosmetik', 'Cosmetici', 'Cosméticos', 'Cosmetica', 'Kosmetika', 'Kosmetika', 'Kosmetyki', 'Косметика'),
    'Costumes':  ('Costumes', 'Costumes', 'Kostüme', 'Costumi', 'Trajes', 'Kostuums', 'Kläder', 'Kostýmy', 'Kostiumy', 'Костюмы'),
    'Minigames': ('Minigames', 'Mini-jeux', 'Minispiele', 'Minigiochi', 'Minijuegos', 'Minigames', 'Minispel', 'Minihry', 'Minigry', 'Мини-игры'),
    'Worn':      ('Costumes: worn after Restart', 'Costumes : après Redémarrer', 'Kostüme: nach dem Neustart', 'Costumi: dopo il riavvio', 'Trajes: tras reiniciar', 'Kostuums: na herstart', 'Kläder: efter omstart', 'Kostýmy: po novém startu', 'Kostiumy: po uruchomieniu od nowa', 'Костюмы: после перезапуска'),
    'Poor':      ('Not enough Coins', 'Pas assez de pièces', 'Zu wenig Münzen', 'Monete insufficienti', 'Faltan monedas', 'Te weinig munten', 'För få mynt', 'Nemáš dost mincí', 'Za mało monet', 'Не хватает монет'),
    'Last_Save': ('Last Save', 'Dernière sauvegarde', 'Letzter Spielstand', 'Ultimo salvataggio', 'Último guardado', 'Laatste opslag', 'Senast sparat', 'Poslední uložení', 'Ostatni zapis', 'Последнее сохранение'),
    'Photo_Take': ('Take a Photo', 'Prendre une photo', 'Foto machen', 'Scatta una foto', 'Hacer una foto', 'Foto maken', 'Ta ett foto', 'Vyfotit', 'Zrób zdjęcie', 'Сделать снимок'),
    'Photo_View': ('View Photos', 'Voir les photos', 'Fotos ansehen', 'Guarda le foto', 'Ver las fotos', "Foto's bekijken", 'Visa foton', 'Prohlížet fotky', 'Obejrzyj zdjęcia', 'Смотреть снимки'),
    'Free':      ('Free Roam', 'Exploration libre', 'Freies Erkunden', 'Esplorazione libera', 'Exploración libre', 'Vrij verkennen', 'Utforska fritt', 'Volný průzkum', 'Swobodna eksploracja', 'Свободная прогулка'),
    'Hunt':      ('Monkey Hunt', 'Chasse aux singes', 'Affenjagd', 'Caccia alle scimmie', 'Caza de monos', 'Apenjacht', 'Apjakt', 'Lov opic', 'Polowanie na małpy', 'Охота на обезьян'),
    'Chase':     ('Convoy Chase', 'Poursuite du convoi', 'Konvoijagd', 'Inseguimento del convoglio', 'Persecución del convoy', 'Konvooijacht', 'Konvojjakt', 'Honička za konvojem', 'Pościg za konwojem', 'Погоня за конвоем'),
    'Free_Plane': ('Free Roam: Plane', 'Exploration : avion', 'Erkunden: Flugzeug', 'Esplora: aereo', 'Explorar: avión', 'Verkennen: vliegtuig', 'Utforska: planet', 'Průzkum: letadlo', 'Eksploracja: samolot', 'Прогулка: самолёт'),
    'Point':     ('Checkpoint', 'Point', 'Kontrollpunkt', 'Punto', 'Punto', 'Checkpoint', 'Kontrollpunkt', 'Kontrolní bod', 'Punkt kontrolny', 'Контрольная точка'),
}.items()}

# ---- names the base pack brings (English there in every language) for the languages that come from another release (tools/lang/fit_releases.py)
RELEASES = {'CZECH': 'cs', 'POLISH': 'pl', 'RUSSIAN': 'ru'}
BASE_TITLE = {      # title: text number -> name
    21: ('Golfová jamka 10', 'Dołek golfowy 10', 'Лунка для гольфа 10'), 23: ('Golfová jamka 11', 'Dołek golfowy 11', 'Лунка для гольфа 11'), 83: ('Golfová jamka 12', 'Dołek golfowy 12', 'Лунка для гольфа 12'),
    24: ('Výběr kontrolního bodu', 'Wybór punktu kontrolnego', 'Выбор контрольной точки'), 27: ('Vynucený režim příběhu', 'Wymuszony tryb opowieści', 'Всегда режим приключения'),
    28: ('Všechny podvůdky odemčeny', 'Wszystkie kody odblokowane', 'Все коды открыты')}
BASE_CHEATS = {
    'Infinite_Sprint': ('Nekonečný sprint', 'Nieskończony sprint', 'Бесконечное ускорение'), 'Invuln_Alex': ('Nezranitelnost – Alex', 'Nietykalność - Alex', 'Неуязвимость - Алекс'),
    'Invuln_Gloria': ('Nezranitelnost – Gloria', 'Nietykalność - Gloria', 'Неуязвимость - Глория'), 'Invuln_Marty': ('Nezranitelnost – Marty', 'Nietykalność - Marty', 'Неуязвимость - Марти'),
    'Peppers': ('Papriky kdykoli', 'Papryczki na życzenie', 'Перцы когда угодно'), 'Giant_Frogs': ('Obří žáby', 'Olbrzymie żaby', 'Гигантские лягушки'), 'Swim_Backwards': ('Plavání pozpátku', 'Pływanie tyłem', 'Плавание задом наперед'),
    'Invisible_NYP': ('Neviditelní Newyorčané', 'Niewidzialni nowojorczycy', 'Невидимые друзья из Нью-Йорка'), 'Fast_Mangoes': ('Rychlá manga', 'Szybkie mango', 'Быстрые манго'), 'Super_Mangoes': ('Super manga', 'Super mango', 'Суперманго'),
    'Penguin_Projectiles': ('Tučňáčí střely', 'Pingwinie pociski', 'Пингвины-снаряды'), 'Super_Buttbounce': ('Gloriin superdopad', 'Superodbicie Glorii', 'Суперпрыжок Глории'), 'Melmans_Trash': ('Melmanovy odpadky', 'Śmieci Melmana', 'Мусор Мелмана'),
    'Song_Skip': ('Přeskočit skladbu', 'Pominięcie piosenki', 'Пропуск песни'), 'Upwarp': ('Skok nahoru', 'Skok w górę', 'Рывок вверх')}
BASE_TITLE.update({22: BASE_CHEATS['Song_Skip'], 25: BASE_CHEATS['Upwarp'], 26: BASE_CHEATS['Melmans_Trash']})
BASE_CROWN = ('Julienova koruna', 'Korona Juliana', 'Корона Джулиана')
BASE_GLOBAL = {28: ('Nový start', 'Od nowa', 'С начала'), 46: NEW['Character_Switch']}
DEMO_TEXTS = {'Restart Demo': ('Nový start dema', 'Demo od nowa', 'Начать демо сначала'), 'Play Demo': ('Hrát demo', 'Graj w demo', 'Играть в демо'),
              'If you restart your progress will be lost.': ('Při novém startu přijdeš o svůj postup.', 'Gdy zaczniesz od nowa, stracisz postępy.', 'Если начать сначала, прогресс будет потерян.')}


def rel(t, lang):
    """The text of one of the languages in RELEASES, from a (Czech, Polish, Russian) tuple or a table by language."""
    return t[lang] if isinstance(t, dict) else t[list(RELEASES).index(lang)]
