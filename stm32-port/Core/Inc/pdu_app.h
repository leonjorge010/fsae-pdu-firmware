/*
 * pdu_app.h - PDU application: ties CAN, sensing, logic and outputs together.
 */
#ifndef PDU_APP_H
#define PDU_APP_H

void pdu_app_init(void);

/* One pass of the main loop. Never blocks. */
void pdu_app_run(void);

#endif /* PDU_APP_H */
