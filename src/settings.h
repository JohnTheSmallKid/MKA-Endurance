#ifndef SETTINGS_H
#define SETTINGS_H

int Settings_Field(unsigned int mask, int shift);
void Settings_SetField(unsigned int mask, int shift, int value);
int Settings_Language(void);
void Settings_KeepLanguage(int language);
int Settings_Online(void);
void Settings_KeepOnline(int bits);

#endif
