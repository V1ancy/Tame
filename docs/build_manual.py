import os
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.enums import TA_LEFT
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Image,
                                Table, TableStyle, PageBreak, NextPageTemplate, CondPageBreak, KeepTogether)
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

HERE = os.path.dirname(os.path.abspath(__file__))
F = "/usr/share/fonts/truetype/dejavu/"
pdfmetrics.registerFont(TTFont("Body", F + "DejaVuSans.ttf"))
pdfmetrics.registerFont(TTFont("BodyB", F + "DejaVuSans-Bold.ttf"))
pdfmetrics.registerFont(TTFont("BodyI", F + "DejaVuSans-Oblique.ttf"))
pdfmetrics.registerFontFamily("Body", normal="Body", bold="BodyB", italic="BodyI", boldItalic="BodyB")

VERSION = "1.2"
ACCENT = colors.HexColor("#a5631b")
INK = colors.HexColor("#2a2927")
GREY = colors.HexColor("#6b6863")
LIGHT = colors.HexColor("#efede8")

body = ParagraphStyle("body", fontName="Body", fontSize=10.5, leading=15.5, textColor=INK, spaceAfter=7, alignment=TA_LEFT)
small = ParagraphStyle("small", parent=body, fontSize=9, leading=12.5, textColor=GREY)
h1 = ParagraphStyle("h1", fontName="BodyB", fontSize=19, leading=24, textColor=INK, spaceBefore=4, spaceAfter=10)
h2 = ParagraphStyle("h2", fontName="BodyB", fontSize=13, leading=17, textColor=ACCENT, spaceBefore=12, spaceAfter=5)
cell = ParagraphStyle("cell", parent=body, fontSize=9, leading=12, spaceAfter=0)
cellb = ParagraphStyle("cellb", parent=cell, fontName="BodyB")
note = ParagraphStyle("note", parent=body, fontSize=9.8, leading=14, backColor=LIGHT, borderPadding=(8, 10, 8, 10),
                      leftIndent=10, rightIndent=10, spaceBefore=6, spaceAfter=12)

from reportlab.lib.utils import ImageReader
_w, _h = ImageReader(os.path.join(HERE, "interface.png")).getSize()
IMG_RATIO = _h / _w

S = []
P = lambda t, st=body: S.append(Paragraph(t, st))


def table(rows, widths):
    data = [[Paragraph(c, cellb if i == 0 else cell) for c in r] for i, r in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1)
    t.setStyle(TableStyle([
        ("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#e6e2da")),
        ("VALIGN", (0, 0), (-1, -1), "TOP"),
        ("LINEBELOW", (0, 0), (-1, -1), 0.4, colors.HexColor("#d5d2cc")),
        ("TOPPADDING", (0, 0), (-1, -1), 5), ("BOTTOMPADDING", (0, 0), (-1, -1), 5),
        ("LEFTPADDING", (0, 0), (-1, -1), 6), ("RIGHTPADDING", (0, 0), (-1, -1), 6),
    ]))
    S.append(t)
    S.append(Spacer(1, 10))


# ------------------------------------------------------------------ cover
S.append(Spacer(1, 70 * mm))
S.append(Paragraph("TAME", ParagraphStyle("c1", fontName="BodyB", fontSize=38, leading=44, textColor=INK)))
S.append(Paragraph("Dietcoke audio", ParagraphStyle("c2", fontName="Body", fontSize=18, leading=26, textColor=ACCENT)))
S.append(Spacer(1, 8))
S.append(Paragraph("Manuel d'utilisation — version " + VERSION, ParagraphStyle("c3", fontName="Body", fontSize=14, leading=20, textColor=GREY)))
S.append(Spacer(1, 18))
S.append(Paragraph("Limiteur d'aigus pour le mastering : baisse le sustain des aigus fatigants<br/>"
                   "et laisse passer leur attaque. Inspiré du Weiss DS1 et du Maselec MPL-2.<br/>"
                   "VST3 (Windows, macOS) et AU (macOS).",
                   ParagraphStyle("c4", parent=body, fontSize=11, leading=16, textColor=GREY)))
S.append(NextPageTemplate("main"))
S.append(PageBreak())

# ------------------------------------------------------------------ 1
P("1. À quoi sert Tame", h1)
P("Ce qui fatigue l'oreille dans les aigus, ce n'est presque jamais la toute première milliseconde d'un son, mais ce qui "
  "suit : la queue d'une sibilante, le souffle d'un crash, des hats trop denses qui s'additionnent. Un égaliseur fixe "
  "baisse les aigus en permanence et éteint le morceau ; un de-esser classique réagit vite et arrondit les attaques, qui "
  "donnent justement la précision et l'air.")
P("Tame fait l'inverse : il laisse passer l'attaque des sons et ne réduit que leur <b>sustain</b>, seulement quand les aigus "
  "dépassent le seuil. La réduction se fait par un égaliseur dynamique (un shelf ou une cloche) : le reste du spectre n'est "
  "jamais touché, et le grave, la 808 et les voix gardent leur niveau.")
P("Sous le seuil, la sortie est identique à l'entrée, au bit près. Tame ne colore rien et n'agit que sur les passages "
  "vraiment trop brillants.", note)

# ------------------------------------------------------------------ 2
P("2. Installation", h1)
P("<b>Windows.</b> Copiez <i>Tame.vst3</i> dans <i>C:\\Program Files\\Common Files\\VST3</i>, puis relancez le scan des "
  "plugins de votre DAW.")
P("<b>macOS.</b> Copiez <i>Tame.vst3</i> dans <i>/Library/Audio/Plug-Ins/VST3</i> et <i>Tame.component</i> (Audio Unit, "
  "pour Logic) dans <i>/Library/Audio/Plug-Ins/Components</i>. Les plugins sont universels (Apple Silicon et Intel).")
P("Le plugin n'est pas notarié par Apple. Si macOS le bloque, ouvrez le Terminal et retirez la mise en quarantaine :<br/>"
  "<font name='Body' size='9'>xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/Tame.vst3</font><br/>"
  "<font name='Body' size='9'>xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/Components/Tame.component</font>", note)
P("Tame fonctionne en stéréo, à toutes les fréquences d'échantillonnage courantes (44,1 à 192 kHz). Il apparaît sous "
  "le nom <b>Tame</b>, fabricant <b>Dietcoke audio</b>.")

# ------------------------------------------------------------------ 3
P("3. Prise en main en une minute", h1)
P("<b>1.</b> Insérez Tame dans la chaîne de mastering, avant Smooth et le limiteur final.")
P("<b>2.</b> Lancez le passage le plus brillant du morceau et descendez <b>Seuil</b> jusqu'à ce que les premières LED "
  "de l'indicateur de réduction s'allument : chaque LED vaut 1 dB de réduction des aigus.")
P("<b>3.</b> Visez une réduction de 0 à 1 dB la plupart du temps, qui monte vers 3 à 6 dB seulement sur les passages "
  "fatigants. Si Tame travaille en continu, le seuil est trop bas.")
P("<b>4.</b> Activez <b>Delta</b> : vous n'entendez plus que ce qui est retiré. On doit y entendre des queues de sibilantes "
  "et de cymbales, sans attaques franches ni musique reconnaissable. Comparez ensuite avec <b>Bypass</b>.")
P("<b>5.</b> Ajustez <b>Fréquence</b> selon ce qui gêne (5 à 8 kHz pour les sibilantes, 8 à 12 kHz pour les hats et les "
  "cymbales) et <b>Attaque</b> selon ce qu'il faut préserver.")
S.append(Spacer(1, 6))
S.append(Image(os.path.join(HERE, "interface.png"), width=170 * mm, height=170 * mm * IMG_RATIO))
P("L'interface de Tame, sur un programme avec kick, caisse claire et souffle.", small)

# ------------------------------------------------------------------ 4
S.append(CondPageBreak(60 * mm))
P("4. Comment ça marche", h1)
P("Détection", h2)
P("Un filtre isole la zone surveillée : un passe-haut du deuxième ordre à la fréquence choisie en Shelf, une cloche d'une "
  "octave environ en Cloche. Son énergie est mesurée sur environ 3 ms : c'est l'énergie des aigus qui compte, pas la "
  "hauteur de leurs crêtes. Au-delà du seuil, la réduction suit un genou doux de 6 dB et un rapport de 8:1, plafonnés "
  "à la <b>Réduction max</b> que vous fixez. Le grave n'atteint jamais le détecteur : une 808 à pleine puissance ne déclenche rien.")
P("L'attaque préservée", h2)
P("La réduction calculée n'est pas appliquée tout de suite : elle arrive après le délai réglé par <b>Attaque</b>. "
  "Pendant ces quelques millisecondes, l'attaque passe intacte ; ensuite, le sustain est baissé. Contrairement à une "
  "attaque lente de compresseur, qui commence à réduire progressivement dès le début du son, ce délai laisse l'attaque "
  "entièrement libre.")
P("Les gros excès ne sont pas pour autant laissés passer. Au-delà de 4 dB de réduction demandée, l'excédent s'applique "
  "immédiatement, comme l'attaque dépendante du programme du Maselec MPL-2 : une sibilante modérée garde son attaque, une "
  "sibilante violente est attrapée dès le début. En négatif, Attaque devient une <b>anticipation</b> : le signal est "
  "retardé de quelques millisecondes et la réduction tombe avant le son, comme un limiteur avec lookahead.")
P("Relâchement automatique", h2)
P("Deux suiveurs travaillent en parallèle et le plus fort l'emporte : l'un rapide (1 ms d'attaque, 40 ms de relâchement), "
  "l'autre lent (80 ms et 400 ms). Sur un événement isolé, la réduction disparaît vite ; sur un passage dense en hats ou en "
  "cymbales, la composante lente prend le relais et évite le pompage.")
P("L'égaliseur dynamique", h2)
P("Seule la partie aiguë est réduite : la sortie vaut le signal d'origine moins une part de sa partie filtrée. En Shelf, "
  "le filtre est un passe-haut du premier ordre, dont le complément exact est un passe-bas : la courbe descend en pente "
  "douce, sans bosse ni creux autour de la fréquence, quelle que soit la réduction. En Cloche, seule une octave environ "
  "est touchée. Tame est à phase minimale : aucune latence, sauf en anticipation.")
P("Stéréo", h2)
P("En <b>Lié</b>, une seule réduction s'applique aux deux canaux, calculée sur la moyenne de leurs énergies : l'image ne "
  "bouge pas, et un hat placé d'un seul côté ne fait pas baisser tout le mix. En <b>M/S</b>, le centre et les côtés ont "
  "chacun leur détection. En <b>Side seul</b>, seuls les aigus des côtés sont réduits : utile pour une version vinyle, "
  "où les aigus stéréo sont les plus difficiles à graver.")

# ------------------------------------------------------------------ 5
S.append(CondPageBreak(90 * mm))
P("5. Référence des réglages", h1)
table([
    ["Réglage", "Plage", "Rôle"],
    ["Seuil", "−48 à 0 dB (défaut −30 dB)", "Niveau d'énergie des aigus à partir duquel la réduction commence. Double-clic : valeur par défaut."],
    ["Réduction max", "0,5 à 15 dB (défaut 6 dB)", "Les aigus ne sont jamais baissés de plus que cette valeur, même sur un passage très fort. En mastering : 2 à 4 dB."],
    ["Fréquence", "2 à 16 kHz (défaut 6 kHz)", "Début de la zone traitée (Shelf) ou son centre (Cloche)."],
    ["Attaque", "−5 à +20 ms (défaut +6 ms)", "En positif : délai avant la réduction, l'attaque passe intacte. À 0 : réaction immédiate. "
                                             "En négatif : anticipation, avec autant de latence (compensée par le DAW)."],
    ["Forme", "Shelf (défaut), Cloche", "Shelf : tout le haut du spectre, en pente douce. Cloche : une zone d'une octave environ."],
    ["Stéréo", "Lié (défaut), M/S, Side seul", "Liaison des deux canaux, traitement centre/côtés séparé, ou côtés seulement."],
    ["Delta", "Marche / arrêt", "N'écoute que ce que Tame retire."],
    ["Bypass", "Marche / arrêt", "Signal d'origine, latence compensée et sans clic. C'est aussi le bypass du DAW."],
    ["Presets, A, B, A → B", "", "Presets d'usine et comparateur à deux mémoires (le réglage en cours est mémorisé quand on bascule)."],
    ["Tips", "Marche / arrêt", "Affiche les info-bulles au survol des réglages."],
], [32 * mm, 42 * mm, 96 * mm])

# ------------------------------------------------------------------ 6
P("6. Lire l'indicateur de réduction", h1)
P("Une colonne de 15 LED, une par dB, de 1 à 15 dB : plus elle descend, plus les aigus "
  "sont réduits. Les LED passent au rouge au-delà de 9 dB. La LED entourée garde la plus forte réduction atteinte. "
  "En mode Lié, une seule colonne (L+R) ; en M/S, une colonne pour le centre (MID) et une pour les côtés (SIDE) ; "
  "en Side seul, seule la colonne SIDE.")
P("La réduction affichée est mesurée sur le son lui-même : ce que les aigus perdent vraiment. À droite, la valeur <b>instantanée</b>, le <b>max</b> atteint depuis l'ouverture (un clic le remet à zéro, ainsi que la "
  "LED entourée) et la <b>Latence</b>, qui n'apparaît qu'en anticipation.")

# ------------------------------------------------------------------ 7
P("7. Dans la chaîne de mastering", h1)
P("Placez Tame <b>avant</b> Smooth et le limiteur final. Tame calme l'énergie des aigus sur plusieurs millisecondes, Smooth "
  "arrondit les crêtes instantanées, le limiteur pose le plafond : chacun fait un travail que les autres ne font pas bien.")
P("Avec un exciter ou une compression vers le haut des aigus (comme le Dolby trick d'Aura Exciter), placez Tame après : "
  "l'exciter remonte l'air faible, Tame plafonne les aigus forts, et les deux forment un compandeur. Gardez alors un réglage "
  "léger sur l'exciter.")
S.append(CondPageBreak(30 * mm))
P("Tame ne remplace pas Unring : Unring vise des résonances étroites, Tame l'énergie d'une large zone d'aigus. Sur un mix "
  "dur à cause d'une résonance précise, commencez par Unring.", note)

# ------------------------------------------------------------------ 8
S.append(CondPageBreak(70 * mm))
P("8. Presets d'usine", h1)
table([
    ["Preset", "Réglages", "Usage"],
    ["Défaut", "Seuil −30 dB, max 6 dB, 6 kHz, +6 ms, Shelf, Lié", "Point de départ en mastering."],
    ["Master doux", "Seuil −32 dB, max 3 dB, 6 kHz, +8 ms", "Juste les passages vraiment trop brillants."],
    ["Sibilantes voix", "Seuil −30 dB, max 9 dB, 7 kHz, 0 ms, Cloche", "Sibilantes attrapées dès le début, air au-dessus intact."],
    ["Hats et cymbales", "Seuil −34 dB, max 6 dB, 8 kHz, +10 ms", "Queues de cymbales et hats denses, attaques préservées."],
    ["Vinyle (side)", "Seuil −36 dB, max 9 dB, 5 kHz, −2 ms, Side seul", "Version vinyle : aigus stéréo contenus, centre intact."],
], [36 * mm, 66 * mm, 68 * mm])
P("Le seuil dépend du niveau des aigus de votre master : ajustez-le toujours avec les LED de réduction et le Delta.", small)

# ------------------------------------------------------------------ 9
S.append(CondPageBreak(90 * mm))
P("9. Caractéristiques techniques", h1)
table([
    ["Élément", "Valeur"],
    ["Formats", "VST3 (Windows, macOS universel), AU (macOS universel)"],
    ["Canaux", "Stéréo (Lié, M/S, Side seul)"],
    ["Latence", "Aucune. En anticipation : la valeur réglée (5 ms maximum), annoncée au DAW qui la compense."],
    ["Détection", "Passe-haut du 2e ordre (Shelf) ou passe-bande Q 1 (Cloche), énergie moyenne sur 3 ms"],
    ["Courbe", "Genou doux de 6 dB, rapport 8:1, réduction maximale réglable de 0,5 à 15 dB"],
    ["Temps", "Délai d'attaque 0 à 20 ms ; au-delà de 4 dB demandés, application immédiate ; relâchement double (40 ms / 400 ms)"],
    ["Égaliseur", "Forme de correction y = x + (g − 1)·H(x) ; Shelf du 1er ordre complémentaire exact, Cloche Q 1 ; phase minimale"],
    ["Sous le seuil", "Sortie identique à l'entrée au bit près"],
    ["Validation", "Testé à chaque compilation : tests du moteur, pluginval au niveau 10 (Windows et macOS) et validation Audio Unit d'Apple"],
], [44 * mm, 126 * mm])

# ------------------------------------------------------------------ 10
P("10. Questions fréquentes", h1)
P("<b>Tame ne fait rien.</b> Le seuil est au-dessus de l'énergie des aigus : descendez-le jusqu'à ce que les LED de réduction "
  "s'allument sur les passages brillants. Vérifiez aussi la fréquence : à 12 kHz, des sibilantes vers 6 kHz "
  "passent sous le détecteur.")
P("<b>Le morceau s'éteint.</b> Le seuil est trop bas et Tame travaille en continu : remontez-le jusqu'à ce que la réduction "
  "retombe vers 0 entre les passages fatigants.")
P("<b>Les attaques de hats ou de caisse claire s'émoussent.</b> Allongez l'attaque (8 à 12 ms) ou remontez le seuil : au-delà de "
  "4 dB de réduction demandée, l'excédent agit sans attendre.")
P("<b>Les sibilantes passent encore au début.</b> Passez l'attaque à 0, voire en négatif pour l'anticipation, et la forme en Cloche "
  "centrée sur la sibilante.")
P("<b>Ça pompe dans les aigus.</b> Sur un passage très dense, la réduction peut suivre le rythme des hats. Remontez légèrement "
  "le seuil ou montez la fréquence pour viser seulement le haut des cymbales.")
P("<b>Pourquoi pas de réglage de relâchement ni de rapport ?</b> Le relâchement s'adapte seul au programme et le rapport est "
  "fixé pour un comportement de limiteur : quatre boutons suffisent à couvrir le mastering.")
S.append(Spacer(1, 16))
P("Tame " + VERSION + " — Dietcoke audio, Bruxelles.", small)


# ------------------------------------------------------------------ page decoration
def cover(c, d):
    c.saveState()
    c.setFillColor(colors.HexColor("#1b1b1d"))
    c.rect(0, A4[1] - 52 * mm, A4[0], 52 * mm, fill=1, stroke=0)
    c.setFillColor(colors.HexColor("#e9a43f"))
    c.rect(0, A4[1] - 54 * mm, A4[0], 2 * mm, fill=1, stroke=0)
    c.restoreState()


def page(c, d):
    c.saveState()
    c.setFont("Body", 8.5)
    c.setFillColor(GREY)
    c.drawString(20 * mm, 12 * mm, "Tame — Manuel")
    c.drawRightString(A4[0] - 20 * mm, 12 * mm, str(d.page))
    c.setStrokeColor(colors.HexColor("#d5d2cc"))
    c.setLineWidth(0.5)
    c.line(20 * mm, 16 * mm, A4[0] - 20 * mm, 16 * mm)
    c.restoreState()


doc = BaseDocTemplate(os.path.join(HERE, "Tame_Manuel.pdf"), pagesize=A4,
                      leftMargin=20 * mm, rightMargin=20 * mm, topMargin=20 * mm, bottomMargin=22 * mm,
                      title="Tame — Manuel", author="Dietcoke audio")
fr = Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")
doc.addPageTemplates([PageTemplate(id="cover", frames=[fr], onPage=cover),
                      PageTemplate(id="main", frames=[fr], onPage=page)])
doc.build(S)
print("ok")
