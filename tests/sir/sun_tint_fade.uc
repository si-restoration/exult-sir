/*
 *  Sun tint light fade scenario: move to the Fawn inn at night and give the
 *  Avatar a lit torch (shape 701), so the lamp palette switch fades.
 */
void sunTintTorch 0x1F93 () {
	UI_error_message("TEST INFO moving to Fawn (946,1760) with a lit torch");
	AVATAR->move_object([946, 1760, 0]);
	var torch = UI_create_new_object(701);
	if (AVATAR->give_last_created()) {
		UI_error_message("TEST INFO torch given");
	}
}
/*
 *  Stay put for the shots (EXULT_SHADED_TELEPORT moves the party).
 */
void sunTintStay 0x1F94 () {
	UI_error_message("TEST INFO staying put");
}
