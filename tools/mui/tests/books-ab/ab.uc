/*
 *  Classic A/B scenario for readable books: a book and a scroll opened by real usecode
 *  (UI_book_mode_ex then say), so the same driver runs on the base binary and on the branch.
 *  Run with books-ab/run.sh (ab.mui pages them).
 */
void abBook 0x1FD0 () {
	UI_book_mode_ex(0, 4);
	say("Of the Banes~~The first Bane was named in the old tongue, and the sages of Monitor wrote that it would be known by its silence.~~");
	say("Of the Order~~The Fellowship of Order keeps the old rule, that a thing set down in ink is a thing that may be kept.~~");
	say("Of Balance~~Where Order and Chaos meet there is a narrow path, and a man may walk it only by leaving both behind him.~~");
	say("Of the Serpent~~Three serpents drew the Isle from the sea, and the Isle remembers.~~");
	say("Of the Ice~~North of the Silver Seed the ice does not melt, and the travellers who go there do not write.~~");
	say("Of the Wells~~The wells of Fawn are older than the Fawn that stands, and what they hold is not water.~~");
	say("Of the Banes~~The first Bane was named in the old tongue, and the sages of Monitor wrote that it would be known by its silence.~~");
	say("Of the Order~~The Fellowship of Order keeps the old rule, that a thing set down in ink is a thing that may be kept.~~");
	say("Of Balance~~Where Order and Chaos meet there is a narrow path, and a man may walk it only by leaving both behind him.~~");
	say("Of the Serpent~~Three serpents drew the Isle from the sea, and the Isle remembers.~~");
	say("Of the Ice~~North of the Silver Seed the ice does not melt, and the travellers who go there do not write.~~");
	say("Of the Wells~~The wells of Fawn are older than the Fawn that stands, and what they hold is not water.~~");
	say("Of the Banes~~The first Bane was named in the old tongue, and the sages of Monitor wrote that it would be known by its silence.~~");
	say("Of the Order~~The Fellowship of Order keeps the old rule, that a thing set down in ink is a thing that may be kept.~~");
	say("Of Balance~~Where Order and Chaos meet there is a narrow path, and a man may walk it only by leaving both behind him.~~");
	say("Of the Serpent~~Three serpents drew the Isle from the sea, and the Isle remembers.~~");
	say("Of the Ice~~North of the Silver Seed the ice does not melt, and the travellers who go there do not write.~~");
	say("Of the Wells~~The wells of Fawn are older than the Fawn that stands, and what they hold is not water.~~");
}
void abScroll 0x1FD1 () {
	UI_book_mode_ex(1, 4);
	say("Be it known to all who read this scroll that the road to Moonshade is shut at the eastern gate until the Mage Council declares otherwise.~~");
	say("Travellers must show their purpose to the guard, and carry no weapon drawn within the walls.~~");
	say("Any who would cross the bridge after dark must carry a lantern and give their name at the toll house.~~");
	say("Be it known to all who read this scroll that the road to Moonshade is shut at the eastern gate until the Mage Council declares otherwise.~~");
	say("Travellers must show their purpose to the guard, and carry no weapon drawn within the walls.~~");
	say("Any who would cross the bridge after dark must carry a lantern and give their name at the toll house.~~");
	say("Be it known to all who read this scroll that the road to Moonshade is shut at the eastern gate until the Mage Council declares otherwise.~~");
	say("Travellers must show their purpose to the guard, and carry no weapon drawn within the walls.~~");
	say("Any who would cross the bridge after dark must carry a lantern and give their name at the toll house.~~");
}
void abBookNext 0x1FD2 () {
	// Two books in one usecode run: the second opens after the first is read through.
	UI_book_mode_ex(0, 4);
	say("A first book.~~Read once and put down.");
	UI_book_mode_ex(0, 4);
	say("A second book, opened by the same usecode run.");
}
void abIdle 0x1FD3 () {
	UI_error_message("TEST INFO books-ab idle");
}
