#ifndef ONLINE_MENU_H
#define ONLINE_MENU_H

#define ONLINE_MENU_PICKED      0x2F10
#define ONLINE_MENU_OPENED      0x2F20
#define ONLINE_MENU_LEFT        0x2F30
#define ONLINE_MENU_RIGHT       0x2F40
#define IS_ONLINE_MENU(number)  ((number) >= ONLINE_MENU_PICKED && (number) < ONLINE_MENU_RIGHT + 0x10)

const char *OnlineMenu_Text(void *table, const char *key);
int OnlineMenu_Check(int number);
int OnlineMenu_Delay(void);
int OnlineMenu_RollbackOff(void);
int OnlineMenu_NumbersOff(void);

#endif
