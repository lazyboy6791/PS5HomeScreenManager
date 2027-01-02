#include "notify_text.h"

#include <string.h>

/* the order of the languages in each row below */
static const char *const kCodes[] = {"en", "de", "fr", "es", "pt", "it", "tr"};
#define NT_LANGS 7

/* English first, then de, fr, es, pt, it, tr. The %s/%d parts stay in the same order. */
static const char *const kTexts[][NT_LANGS] = {
    {"Home Screen Manager %s running\nMenu: http://%s:%d%s",
     "Home Screen Manager %s läuft\nMenü: http://%s:%d%s",
     "Home Screen Manager %s est lancé\nMenu : http://%s:%d%s",
     "Home Screen Manager %s en ejecución\nMenú: http://%s:%d%s",
     "Home Screen Manager %s em execução\nMenu: http://%s:%d%s",
     "Home Screen Manager %s in esecuzione\nMenu: http://%s:%d%s",
     "Home Screen Manager %s çalışıyor\nMenü: http://%s:%d%s"},
    {"\n(re-hid tiles the system restored)",
     "\n(vom System zurückgebrachte Kacheln wieder ausgeblendet)",
     "\n(vignettes remises par le système masquées à nouveau)",
     "\n(iconos que el sistema volvió a mostrar ocultados de nuevo)",
     "\n(ícones trazidos de volta pelo sistema ocultados de novo)",
     "\n(riquadri riportati dal sistema nascosti di nuovo)",
     "\n(sistemin geri getirdiği kutucuklar yeniden gizlendi)"},
    {"Home Screen Manager %s running on port %d",
     "Home Screen Manager %s läuft auf Port %d",
     "Home Screen Manager %s est lancé sur le port %d",
     "Home Screen Manager %s en ejecución en el puerto %d",
     "Home Screen Manager %s em execução na porta %d",
     "Home Screen Manager %s in esecuzione sulla porta %d",
     "Home Screen Manager %s, %d numaralı bağlantı noktasında çalışıyor"},
    {"Home Screen Manager: backup failed (%s)",
     "Home Screen Manager: Sicherung fehlgeschlagen (%s)",
     "Home Screen Manager : échec de la sauvegarde (%s)",
     "Home Screen Manager: falló la copia de seguridad (%s)",
     "Home Screen Manager: a cópia de segurança falhou (%s)",
     "Home Screen Manager: backup non riuscito (%s)",
     "Home Screen Manager: yedekleme başarısız (%s)"},
    {"Home Screen Manager: port %d is busy.\nRestart the PS5 and try again.",
     "Home Screen Manager: Port %d ist belegt.\nStarte die PS5 neu und versuche es erneut.",
     "Home Screen Manager : le port %d est occupé.\nRedémarrez la PS5 et réessayez.",
     "Home Screen Manager: el puerto %d está ocupado.\nReinicia la PS5 y vuelve a intentarlo.",
     "Home Screen Manager: a porta %d está ocupada.\nReinicie o PS5 e tente de novo.",
     "Home Screen Manager: la porta %d è occupata.\nRiavvia la PS5 e riprova.",
     "Home Screen Manager: %d numaralı bağlantı noktası meşgul.\nPS5'i yeniden başlatıp tekrar deneyin."},
    {"Home Screen Manager: couldn't open the browser.\nUse http://%s:%d from a phone/PC.",
     "Home Screen Manager: Der Browser konnte nicht geöffnet werden.\nVerwende http://%s:%d vom Handy/PC.",
     "Home Screen Manager : impossible d'ouvrir le navigateur.\nUtilisez http://%s:%d depuis un téléphone/PC.",
     "Home Screen Manager: no se pudo abrir el navegador.\nUsa http://%s:%d desde un móvil/PC.",
     "Home Screen Manager: não foi possível abrir o navegador.\nUse http://%s:%d em um celular/PC.",
     "Home Screen Manager: impossibile aprire il browser.\nUsa http://%s:%d da un telefono/PC.",
     "Home Screen Manager: tarayıcı açılamadı.\nTelefondan/bilgisayardan http://%s:%d adresini kullanın."},
    {"Home Screen Manager closed",
     "Home Screen Manager beendet",
     "Home Screen Manager fermé",
     "Home Screen Manager cerrado",
     "Home Screen Manager encerrado",
     "Home Screen Manager chiuso",
     "Home Screen Manager kapatıldı"},
    {"Home Screen Manager v%s is available on GitHub and the ProsperoStore",
     "Home Screen Manager v%s ist auf GitHub und im ProsperoStore verfügbar",
     "Home Screen Manager v%s est disponible sur GitHub et ProsperoStore",
     "Home Screen Manager v%s está disponible en GitHub y en ProsperoStore",
     "O Home Screen Manager v%s está disponível no GitHub e na ProsperoStore",
     "Home Screen Manager v%s è disponibile su GitHub e ProsperoStore",
     "Home Screen Manager v%s GitHub'da ve ProsperoStore'da kullanıma hazır"},
    /* Animated Backgrounds (the copy of LiveShell shows no notifications of its own) */
    {"Home Screen Manager: Animated Backgrounds stopped because the home screen crashed.",
     "Home Screen Manager: Die animierten Hintergründe wurden beendet, weil der Startbildschirm abgestürzt ist.",
     "Home Screen Manager : les arrière-plans animés se sont arrêtés car l'écran d'accueil a planté.",
     "Home Screen Manager: los fondos animados se detuvieron porque la pantalla de inicio falló.",
     "Home Screen Manager: os fundos animados pararam porque a tela inicial travou.",
     "Home Screen Manager: gli sfondi animati si sono fermati perché la schermata home si è bloccata.",
     "Home Screen Manager: Ana ekran çöktüğü için hareketli arka planlar durduruldu."},
    {"Home Screen Manager: The Animated Background did not start because the home screen crashed last time. Start it again manually.",
     "Home Screen Manager: Der animierte Hintergrund wurde nicht gestartet, weil der Startbildschirm beim letzten Mal abgestürzt ist. Starte ihn von Hand neu.",
     "Home Screen Manager : l'arrière-plan animé n'a pas démarré car l'écran d'accueil a planté la dernière fois. Relancez-le manuellement.",
     "Home Screen Manager: el fondo animado no se inició porque la pantalla de inicio falló la última vez. Vuelve a iniciarlo manualmente.",
     "Home Screen Manager: o fundo animado não foi iniciado porque a tela inicial travou da última vez. Inicie-o de novo manualmente.",
     "Home Screen Manager: lo sfondo animato non è stato avviato perché la schermata home si è bloccata l'ultima volta. Avvialo di nuovo manualmente.",
     "Home Screen Manager: Ana ekran geçen sefer çöktüğü için hareketli arka plan başlatılmadı. Elle yeniden başlat."},
    {"Home Screen Manager: Animated Backgrounds could not start.",
     "Home Screen Manager: Die animierten Hintergründe konnten nicht starten.",
     "Home Screen Manager : les arrière-plans animés n'ont pas pu démarrer.",
     "Home Screen Manager: los fondos animados no se pudieron iniciar.",
     "Home Screen Manager: não foi possível iniciar os fundos animados.",
     "Home Screen Manager: non è stato possibile avviare gli sfondi animati.",
     "Home Screen Manager: Hareketli arka planlar başlatılamadı."},
    /* the preset of the user's own start-up message */
    {"\xF0\x9F\x95\xB9\xEF\xB8\x8F All of Your Payloads are Loaded. Time to Start Playing! \xF0\x9F\x8E\xAE",
     "\xF0\x9F\x95\xB9\xEF\xB8\x8F Alle deine Payloads sind geladen. Zeit zum Spielen! \xF0\x9F\x8E\xAE",
     "\xF0\x9F\x95\xB9\xEF\xB8\x8F Tous vos payloads sont chargés. À vous de jouer ! \xF0\x9F\x8E\xAE",
     "\xF0\x9F\x95\xB9\xEF\xB8\x8F Todos tus payloads están cargados. ¡A jugar! \xF0\x9F\x8E\xAE",
     "\xF0\x9F\x95\xB9\xEF\xB8\x8F Todos os seus payloads foram carregados. Hora de jogar! \xF0\x9F\x8E\xAE",
     "\xF0\x9F\x95\xB9\xEF\xB8\x8F Tutti i tuoi payload sono caricati. È ora di giocare! \xF0\x9F\x8E\xAE",
     "\xF0\x9F\x95\xB9\xEF\xB8\x8F Tüm payload'larınız yüklendi. Oynama zamanı! \xF0\x9F\x8E\xAE"},
};

static volatile int g_lang; /* index into kCodes; 0 = English */

void nt_set_lang(const char *code) {
  int l = 0;
  for (int i = 0; i < NT_LANGS; i++)
    if (code && !strcmp(code, kCodes[i])) l = i;
  g_lang = l;
}

const char *nt(const char *en) {
  int l = g_lang;
  if (l <= 0 || l >= NT_LANGS) return en;
  for (size_t i = 0; i < sizeof(kTexts) / sizeof(kTexts[0]); i++)
    if (!strcmp(kTexts[i][0], en)) return kTexts[i][l];
  return en;
}
