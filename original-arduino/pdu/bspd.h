/check for BSPD Fault
//set CAN FRAME to send status to ECU

void checkBSPDFault()
{
  if(digitalRead(BSPD_FAULT_PIN) == HIGH)
  {
    PDU_DATA[3] = 0x01; //fault
  }
  else
  {
    PDU_DATA[3] = 0x00; // good
  }
}
