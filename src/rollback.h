#ifndef ROLLBACK_H
#define ROLLBACK_H

#define ROLLBACK_FRAMES     12

int Rollback_Start(void);
void Rollback_Stop(void);
int Rollback_IsOn(void);
void Rollback_Save(int frame);
int Rollback_NewestSaved(void);
int Rollback_PictureIsDone(void);
void Rollback_KeepQueue(void);
int Rollback_HasRoom(int frame);
int Rollback_OldestSaved(void);
int Rollback_Nearest(int frame);
void Rollback_GoTo(int frame);
void Rollback_Done(void);

extern int rollback_replaying;
extern int rollback_save_time[2];
extern unsigned int rollback_pages, rollback_late_pages, rollback_logged, rollback_room;

#endif
